// Copies, equality and order of the types of driver.h.
#include "driver.h"

struct pure_scenario pure_scenario_clone(const struct pure_scenario *x) {
    struct pure_scenario copy = *x;
    copy.plan = plan_clone(&copy.plan);
    copy.slots = plan_value_list_clone(copy.slots);
    copy.derives = core_eval_step_list_option_list_clone(copy.derives);
    copy.cached_derives = plan_value_option_list_clone(copy.cached_derives);
    return copy;
}
bool pure_scenario_equal(const struct pure_scenario *a, const struct pure_scenario *b) {
    return plan_equal(&a->plan, &b->plan) && plan_value_list_equal(a->slots, b->slots) && core_eval_step_list_option_list_equal(a->derives, b->derives) && plan_value_option_list_equal(a->cached_derives, b->cached_derives);
}
int pure_scenario_compare(const struct pure_scenario *a, const struct pure_scenario *b) {
    int order = plan_compare(&a->plan, &b->plan);
    if (!order) order = plan_value_list_compare(a->slots, b->slots);
    if (!order) order = core_eval_step_list_option_list_compare(a->derives, b->derives);
    return order ? order : plan_value_option_list_compare(a->cached_derives, b->cached_derives);
}
struct pure_scope pure_scope_clone(const struct pure_scope *x) {
    struct pure_scope copy = *x;
    copy.read_slots = plan_value_list_clone(copy.read_slots);
    copy.derives = core_eval_step_list_option_list_clone(copy.derives);
    copy.params = plan_value_list_clone(copy.params);
    copy.allowed_writes = u32_list_option_clone(copy.allowed_writes);
    return copy;
}
bool pure_scope_equal(const struct pure_scope *a, const struct pure_scope *b) {
    return plan_value_list_equal(a->read_slots, b->read_slots) && (a->write_slots == b->write_slots || (a->write_slots && b->write_slots && plan_value_list_equal((*a->write_slots), (*b->write_slots)))) && core_eval_step_list_option_list_equal(a->derives, b->derives) && (a->cached_derives == b->cached_derives || (a->cached_derives && b->cached_derives && plan_value_option_list_equal((*a->cached_derives), (*b->cached_derives)))) && plan_value_list_equal(a->params, b->params) && u32_list_option_equal(a->allowed_writes, b->allowed_writes);
}
int pure_scope_compare(const struct pure_scope *a, const struct pure_scope *b) {
    int order = plan_value_list_compare(a->read_slots, b->read_slots);
    if (!order) order = (!a->write_slots || !b->write_slots ? !!a->write_slots - !!b->write_slots : plan_value_list_compare((*a->write_slots), (*b->write_slots)));
    if (!order) order = core_eval_step_list_option_list_compare(a->derives, b->derives);
    if (!order) order = (!a->cached_derives || !b->cached_derives ? !!a->cached_derives - !!b->cached_derives : plan_value_option_list_compare((*a->cached_derives), (*b->cached_derives)));
    if (!order) order = plan_value_list_compare(a->params, b->params);
    return order ? order : u32_list_option_compare(a->allowed_writes, b->allowed_writes);
}
struct bake_run_error bake_run_error_clone(const struct bake_run_error *x) {
    struct bake_run_error copy = *x;
    switch (copy.kind) {
    case BAKE_RUN_ERROR_TRAP:
        copy.trap = trap_clone(&copy.trap);
        break;
    default:
        break;
    }
    return copy;
}
bool bake_run_error_equal(const struct bake_run_error *a, const struct bake_run_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BAKE_RUN_ERROR_KERNEL_SCHEMA_MISMATCH:
        return a->kernel_schema_mismatch.plan == b->kernel_schema_mismatch.plan && a->kernel_schema_mismatch.kernel == b->kernel_schema_mismatch.kernel;
    case BAKE_RUN_ERROR_APP_MISMATCH:
        return slice_equal(a->app_mismatch.plan, b->app_mismatch.plan) && slice_equal(a->app_mismatch.host, b->app_mismatch.host) && slice_equal(a->app_mismatch.fix, b->app_mismatch.fix);
    case BAKE_RUN_ERROR_PLAN:
        return plan_error_equal(&a->plan, &b->plan);
    case BAKE_RUN_ERROR_TRAP:
        return trap_equal(&a->trap, &b->trap);
    case BAKE_RUN_ERROR_KERNEL:
        return slice_equal(a->kernel, b->kernel);
    case BAKE_RUN_ERROR_DATA:
        return slice_equal(a->data.resource, b->data.resource) && data_error_equal(&a->data.error, &b->data.error);
    case BAKE_RUN_ERROR_SHAPE:
        return slice_equal(a->shape.resource, b->shape.resource) && slice_equal(a->shape.why, b->shape.why);
    case BAKE_RUN_ERROR_ROUTE:
        return slice_equal(a->route, b->route);
    case BAKE_RUN_ERROR_EVAL:
        return slice_equal(a->eval, b->eval);
    default:
        return true;
    }
}
int bake_run_error_compare(const struct bake_run_error *a, const struct bake_run_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BAKE_RUN_ERROR_KERNEL_SCHEMA_MISMATCH: {
        int order = (a->kernel_schema_mismatch.plan > b->kernel_schema_mismatch.plan) - (a->kernel_schema_mismatch.plan < b->kernel_schema_mismatch.plan);
        return order ? order : (a->kernel_schema_mismatch.kernel > b->kernel_schema_mismatch.kernel) - (a->kernel_schema_mismatch.kernel < b->kernel_schema_mismatch.kernel);
    }
    case BAKE_RUN_ERROR_APP_MISMATCH: {
        int order = slice_compare(a->app_mismatch.plan, b->app_mismatch.plan);
        if (!order) order = slice_compare(a->app_mismatch.host, b->app_mismatch.host);
        return order ? order : slice_compare(a->app_mismatch.fix, b->app_mismatch.fix);
    }
    case BAKE_RUN_ERROR_PLAN: {
        return plan_error_compare(&a->plan, &b->plan);
    }
    case BAKE_RUN_ERROR_TRAP: {
        return trap_compare(&a->trap, &b->trap);
    }
    case BAKE_RUN_ERROR_KERNEL: {
        return slice_compare(a->kernel, b->kernel);
    }
    case BAKE_RUN_ERROR_DATA: {
        int order = slice_compare(a->data.resource, b->data.resource);
        return order ? order : data_error_compare(&a->data.error, &b->data.error);
    }
    case BAKE_RUN_ERROR_SHAPE: {
        int order = slice_compare(a->shape.resource, b->shape.resource);
        return order ? order : slice_compare(a->shape.why, b->shape.why);
    }
    case BAKE_RUN_ERROR_ROUTE: {
        return slice_compare(a->route, b->route);
    }
    case BAKE_RUN_ERROR_EVAL: {
        return slice_compare(a->eval, b->eval);
    }
    default:
        return 0;
    }
}
struct lowered_key lowered_key_clone(const struct lowered_key *x) {
    struct lowered_key copy = *x;
    copy.strings = SHARE(copy.strings);
    copy.declared_views = slice_declared_view_map_clone(copy.declared_views);
    return copy;
}
bool lowered_key_equal(const struct lowered_key *a, const struct lowered_key *b) {
    return (a->strings == b->strings || (a->strings && b->strings && strings_strings_equal(a->strings, b->strings))) && slice_option_equal(a->asset_root, b->asset_root) && json_option_equal(a->manifest, b->manifest) && capture_sites_equal(a->capture, b->capture) && a->profile == b->profile && a->tier == b->tier && slice_option_equal(a->host, b->host) && a->web_target == b->web_target && slice_declared_view_map_equal(a->declared_views, b->declared_views);
}
int lowered_key_compare(const struct lowered_key *a, const struct lowered_key *b) {
    int order = (!a->strings || !b->strings ? !!a->strings - !!b->strings : strings_strings_compare(a->strings, b->strings));
    if (!order) order = slice_option_compare(a->asset_root, b->asset_root);
    if (!order) order = json_option_compare(a->manifest, b->manifest);
    if (!order) order = capture_sites_compare(a->capture, b->capture);
    if (!order) order = (a->profile > b->profile) - (a->profile < b->profile);
    if (!order) order = (a->tier > b->tier) - (a->tier < b->tier);
    if (!order) order = slice_option_compare(a->host, b->host);
    if (!order) order = (a->web_target > b->web_target) - (a->web_target < b->web_target);
    return order ? order : slice_declared_view_map_compare(a->declared_views, b->declared_views);
}
struct cache_lowered cache_lowered_clone(const struct cache_lowered *x) {
    struct cache_lowered copy = *x;
    copy.file = ast_file_clone(&copy.file);
    copy.key = lowered_key_clone(&copy.key);
    copy.reads = lower_reads_clone(&copy.reads);
    copy.plan = plan_clone(&copy.plan);
    copy.sites = sites_option_clone(copy.sites);
    copy.icon_paths = slice_list_clone(copy.icon_paths);
    return copy;
}
bool cache_lowered_equal(const struct cache_lowered *a, const struct cache_lowered *b) {
    return ast_file_equal(&a->file, &b->file) && lowered_key_equal(&a->key, &b->key) && lower_reads_equal(&a->reads, &b->reads) && plan_equal(&a->plan, &b->plan) && sites_option_equal(a->sites, b->sites) && slice_list_equal(a->icon_paths, b->icon_paths);
}
int cache_lowered_compare(const struct cache_lowered *a, const struct cache_lowered *b) {
    int order = ast_file_compare(&a->file, &b->file);
    if (!order) order = lowered_key_compare(&a->key, &b->key);
    if (!order) order = lower_reads_compare(&a->reads, &b->reads);
    if (!order) order = plan_compare(&a->plan, &b->plan);
    if (!order) order = sites_option_compare(a->sites, b->sites);
    return order ? order : slice_list_compare(a->icon_paths, b->icon_paths);
}
struct cached_file_unit cached_file_unit_clone(const struct cached_file_unit *x) {
    struct cached_file_unit copy = *x;
    copy.file = SHARE(copy.file);
    copy.summary = SHARE(copy.summary);
    return copy;
}
bool cached_file_unit_equal(const struct cached_file_unit *a, const struct cached_file_unit *b) {
    return (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && (a->summary == b->summary || (a->summary && b->summary && file_ref_summary_equal(a->summary, b->summary)));
}
int cached_file_unit_compare(const struct cached_file_unit *a, const struct cached_file_unit *b) {
    int order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    return order ? order : (!a->summary || !b->summary ? !!a->summary - !!b->summary : file_ref_summary_compare(a->summary, b->summary));
}
struct driver_cache_entry_slice driver_cache_entry_slice_clone(const struct driver_cache_entry_slice *x) {
    return *x;
}
bool driver_cache_entry_slice_equal(const struct driver_cache_entry_slice *a, const struct driver_cache_entry_slice *b) {
    return slice_equal(a->value, b->value) && a->last_used == b->last_used;
}
int driver_cache_entry_slice_compare(const struct driver_cache_entry_slice *a, const struct driver_cache_entry_slice *b) {
    int order = slice_compare(a->value, b->value);
    return order ? order : (a->last_used > b->last_used) - (a->last_used < b->last_used);
}
struct driver_cache_entry_cached_file_unit driver_cache_entry_cached_file_unit_clone(const struct driver_cache_entry_cached_file_unit *x) {
    struct driver_cache_entry_cached_file_unit copy = *x;
    copy.value = cached_file_unit_clone(&copy.value);
    return copy;
}
bool driver_cache_entry_cached_file_unit_equal(const struct driver_cache_entry_cached_file_unit *a, const struct driver_cache_entry_cached_file_unit *b) {
    return cached_file_unit_equal(&a->value, &b->value) && a->last_used == b->last_used;
}
int driver_cache_entry_cached_file_unit_compare(const struct driver_cache_entry_cached_file_unit *a, const struct driver_cache_entry_cached_file_unit *b) {
    int order = cached_file_unit_compare(&a->value, &b->value);
    return order ? order : (a->last_used > b->last_used) - (a->last_used < b->last_used);
}
struct driver_cache_entry_design_shared driver_cache_entry_design_shared_clone(const struct driver_cache_entry_design_shared *x) {
    struct driver_cache_entry_design_shared copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
bool driver_cache_entry_design_shared_equal(const struct driver_cache_entry_design_shared *a, const struct driver_cache_entry_design_shared *b) {
    return (a->value == b->value || (a->value && b->value && design_equal(a->value, b->value))) && a->last_used == b->last_used;
}
int driver_cache_entry_design_shared_compare(const struct driver_cache_entry_design_shared *a, const struct driver_cache_entry_design_shared *b) {
    int order = (!a->value || !b->value ? !!a->value - !!b->value : design_compare(a->value, b->value));
    return order ? order : (a->last_used > b->last_used) - (a->last_used < b->last_used);
}
struct slice_u8_x32_pair_cached_file_unit_map slice_u8_x32_pair_cached_file_unit_map_clone(struct slice_u8_x32_pair_cached_file_unit_map x) {
    struct slice_u8_x32_pair_cached_file_unit_map copy = COPY(x);
    EACH (item, copy) {
        item->value = cached_file_unit_clone(&item->value);
    }
    return copy;
}
bool slice_u8_x32_pair_cached_file_unit_map_equal(struct slice_u8_x32_pair_cached_file_unit_map a, struct slice_u8_x32_pair_cached_file_unit_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u8_x32_pair_equal(&a.at[i].key, &b.at[i].key) && cached_file_unit_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_u8_x32_pair_cached_file_unit_map_compare(struct slice_u8_x32_pair_cached_file_unit_map a, struct slice_u8_x32_pair_cached_file_unit_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u8_x32_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = cached_file_unit_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct file_load file_load_clone(const struct file_load *x) {
    struct file_load copy = *x;
    copy.evicted = slice_u8_x32_pair_cached_file_unit_map_clone(copy.evicted);
    return copy;
}
bool file_load_equal(const struct file_load *a, const struct file_load *b) {
    return a->before == b->before && slice_u8_x32_pair_cached_file_unit_map_equal(a->evicted, b->evicted);
}
int file_load_compare(const struct file_load *a, const struct file_load *b) {
    int order = (a->before > b->before) - (a->before < b->before);
    return order ? order : slice_u8_x32_pair_cached_file_unit_map_compare(a->evicted, b->evicted);
}
struct cache_stats cache_stats_clone(const struct cache_stats *x) {
    return *x;
}
bool cache_stats_equal(const struct cache_stats *a, const struct cache_stats *b) {
    return a->file_hits == b->file_hits && a->file_misses == b->file_misses && a->design_hits == b->design_hits && a->design_misses == b->design_misses && a->data_hits == b->data_hits && a->data_misses == b->data_misses && a->plan_hits == b->plan_hits;
}
int cache_stats_compare(const struct cache_stats *a, const struct cache_stats *b) {
    int order = (a->file_hits > b->file_hits) - (a->file_hits < b->file_hits);
    if (!order) order = (a->file_misses > b->file_misses) - (a->file_misses < b->file_misses);
    if (!order) order = (a->design_hits > b->design_hits) - (a->design_hits < b->design_hits);
    if (!order) order = (a->design_misses > b->design_misses) - (a->design_misses < b->design_misses);
    if (!order) order = (a->data_hits > b->data_hits) - (a->data_hits < b->data_hits);
    if (!order) order = (a->data_misses > b->data_misses) - (a->data_misses < b->data_misses);
    return order ? order : (a->plan_hits > b->plan_hits) - (a->plan_hits < b->plan_hits);
}
struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map_clone(struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map x) {
    struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map copy = COPY(x);
    EACH (item, copy) {
        item->value = driver_cache_entry_cached_file_unit_clone(&item->value);
    }
    return copy;
}
bool slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map_equal(struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map a, struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u8_x32_pair_equal(&a.at[i].key, &b.at[i].key) && driver_cache_entry_cached_file_unit_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map_compare(struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map a, struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u8_x32_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = driver_cache_entry_cached_file_unit_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_x32_driver_cache_entry_design_shared_map u8_x32_driver_cache_entry_design_shared_map_clone(struct u8_x32_driver_cache_entry_design_shared_map x) {
    struct u8_x32_driver_cache_entry_design_shared_map copy = COPY(x);
    EACH (item, copy) {
        item->value = driver_cache_entry_design_shared_clone(&item->value);
    }
    return copy;
}
bool u8_x32_driver_cache_entry_design_shared_map_equal(struct u8_x32_driver_cache_entry_design_shared_map a, struct u8_x32_driver_cache_entry_design_shared_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_x32_equal(&a.at[i].key, &b.at[i].key) && driver_cache_entry_design_shared_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u8_x32_driver_cache_entry_design_shared_map_compare(struct u8_x32_driver_cache_entry_design_shared_map a, struct u8_x32_driver_cache_entry_design_shared_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_x32_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = driver_cache_entry_design_shared_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u8_x32_pair_driver_cache_entry_slice_map slice_u8_x32_pair_driver_cache_entry_slice_map_clone(struct slice_u8_x32_pair_driver_cache_entry_slice_map x) {
    struct slice_u8_x32_pair_driver_cache_entry_slice_map copy = COPY(x);
    return copy;
}
bool slice_u8_x32_pair_driver_cache_entry_slice_map_equal(struct slice_u8_x32_pair_driver_cache_entry_slice_map a, struct slice_u8_x32_pair_driver_cache_entry_slice_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u8_x32_pair_equal(&a.at[i].key, &b.at[i].key) && driver_cache_entry_slice_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_u8_x32_pair_driver_cache_entry_slice_map_compare(struct slice_u8_x32_pair_driver_cache_entry_slice_map a, struct slice_u8_x32_pair_driver_cache_entry_slice_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u8_x32_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = driver_cache_entry_slice_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct session_cache session_cache_clone(const struct session_cache *x) {
    struct session_cache copy = *x;
    copy.files = slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map_clone(copy.files);
    copy.designs = u8_x32_driver_cache_entry_design_shared_map_clone(copy.designs);
    copy.data = slice_u8_x32_pair_driver_cache_entry_slice_map_clone(copy.data);
    copy.lowered = copy.lowered ? BOX(cache_lowered_clone(copy.lowered)) : nullptr;
    return copy;
}
bool session_cache_equal(const struct session_cache *a, const struct session_cache *b) {
    return a->tick == b->tick && slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map_equal(a->files, b->files) && u8_x32_driver_cache_entry_design_shared_map_equal(a->designs, b->designs) && slice_u8_x32_pair_driver_cache_entry_slice_map_equal(a->data, b->data) && (a->lowered == b->lowered || (a->lowered && b->lowered && cache_lowered_equal(a->lowered, b->lowered))) && cache_stats_equal(&a->stats, &b->stats);
}
int session_cache_compare(const struct session_cache *a, const struct session_cache *b) {
    int order = (a->tick > b->tick) - (a->tick < b->tick);
    if (!order) order = slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map_compare(a->files, b->files);
    if (!order) order = u8_x32_driver_cache_entry_design_shared_map_compare(a->designs, b->designs);
    if (!order) order = slice_u8_x32_pair_driver_cache_entry_slice_map_compare(a->data, b->data);
    if (!order) order = (!a->lowered || !b->lowered ? !!a->lowered - !!b->lowered : cache_lowered_compare(a->lowered, b->lowered));
    return order ? order : cache_stats_compare(&a->stats, &b->stats);
}
struct slice_event_stream_pair_list slice_event_stream_pair_list_clone(struct slice_event_stream_pair_list x) {
    struct slice_event_stream_pair_list copy = COPY(x);
    return copy;
}
bool slice_event_stream_pair_list_equal(struct slice_event_stream_pair_list a, struct slice_event_stream_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_event_stream_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_event_stream_pair_list_compare(struct slice_event_stream_pair_list a, struct slice_event_stream_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_event_stream_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_event_stream_pair_list_slice_result slice_event_stream_pair_list_slice_result_clone(const struct slice_event_stream_pair_list_slice_result *x) {
    struct slice_event_stream_pair_list_slice_result copy = *x;
    if (copy.ok) copy.value = slice_event_stream_pair_list_clone(copy.value);
    return copy;
}
bool slice_event_stream_pair_list_slice_result_equal(const struct slice_event_stream_pair_list_slice_result *a, const struct slice_event_stream_pair_list_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? slice_event_stream_pair_list_equal(a->value, b->value) : slice_equal(a->error, b->error);
}
int slice_event_stream_pair_list_slice_result_compare(const struct slice_event_stream_pair_list_slice_result *a, const struct slice_event_stream_pair_list_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? slice_event_stream_pair_list_compare(a->value, b->value) : slice_compare(a->error, b->error);
}
struct source_map source_map_clone(const struct source_map *x) {
    struct source_map copy = *x;
    copy.sites = SHARE(copy.sites);
    copy.unpruned = SHARE(copy.unpruned);
    copy.sources = SHARE(copy.sources);
    copy.snapshot_input = SHARE(copy.snapshot_input);
    copy.graph_base = SHARE(copy.graph_base);
    copy.event_streams = slice_event_stream_pair_list_slice_result_clone(&copy.event_streams);
    copy.declared_modals = slice_list_clone(copy.declared_modals);
    copy.collection = SHARE(copy.collection);
    return copy;
}
bool source_map_equal(const struct source_map *a, const struct source_map *b) {
    return (a->sites == b->sites || (a->sites && b->sites && sites_equal(a->sites, b->sites))) && (a->unpruned == b->unpruned || (a->unpruned && b->unpruned && plan_source_map_pair_equal(a->unpruned, b->unpruned))) && (a->sources == b->sources || (a->sources && b->sources && sources_sources_equal(a->sources, b->sources))) && (a->snapshot_input == b->snapshot_input || (a->snapshot_input && b->snapshot_input && slice_ast_file_pair_equal(a->snapshot_input, b->snapshot_input))) && (a->graph_base == b->graph_base || (a->graph_base && b->graph_base && graph_base_equal(a->graph_base, b->graph_base))) && slice_event_stream_pair_list_slice_result_equal(&a->event_streams, &b->event_streams) && a->wrote_notfound == b->wrote_notfound && slice_list_equal(a->declared_modals, b->declared_modals) && a->walks_visits == b->walks_visits && (a->collection == b->collection || (a->collection && b->collection && collection_sites_equal(a->collection, b->collection)));
}
int source_map_compare(const struct source_map *a, const struct source_map *b) {
    int order = (!a->sites || !b->sites ? !!a->sites - !!b->sites : sites_compare(a->sites, b->sites));
    if (!order) order = (!a->unpruned || !b->unpruned ? !!a->unpruned - !!b->unpruned : plan_source_map_pair_compare(a->unpruned, b->unpruned));
    if (!order) order = (!a->sources || !b->sources ? !!a->sources - !!b->sources : sources_sources_compare(a->sources, b->sources));
    if (!order) order = (!a->snapshot_input || !b->snapshot_input ? !!a->snapshot_input - !!b->snapshot_input : slice_ast_file_pair_compare(a->snapshot_input, b->snapshot_input));
    if (!order) order = (!a->graph_base || !b->graph_base ? !!a->graph_base - !!b->graph_base : graph_base_compare(a->graph_base, b->graph_base));
    if (!order) order = slice_event_stream_pair_list_slice_result_compare(&a->event_streams, &b->event_streams);
    if (!order) order = (a->wrote_notfound > b->wrote_notfound) - (a->wrote_notfound < b->wrote_notfound);
    if (!order) order = slice_list_compare(a->declared_modals, b->declared_modals);
    if (!order) order = (a->walks_visits > b->walks_visits) - (a->walks_visits < b->walks_visits);
    return order ? order : (!a->collection || !b->collection ? !!a->collection - !!b->collection : collection_sites_compare(a->collection, b->collection));
}
struct compiled_collection compiled_collection_clone(const struct compiled_collection *x) {
    struct compiled_collection copy = *x;
    copy.envelope = u8_list_clone(copy.envelope);
    copy.plan = collection_plan_clone(&copy.plan);
    copy.map = source_map_clone(&copy.map);
    return copy;
}
bool compiled_collection_equal(const struct compiled_collection *a, const struct compiled_collection *b) {
    return u8_list_equal(a->envelope, b->envelope) && collection_plan_equal(&a->plan, &b->plan) && source_map_equal(&a->map, &b->map) && slice_equal(a->directory, b->directory);
}
int compiled_collection_compare(const struct compiled_collection *a, const struct compiled_collection *b) {
    int order = u8_list_compare(a->envelope, b->envelope);
    if (!order) order = collection_plan_compare(&a->plan, &b->plan);
    if (!order) order = source_map_compare(&a->map, &b->map);
    return order ? order : slice_compare(a->directory, b->directory);
}
struct port_compiled port_compiled_clone(const struct port_compiled *x) {
    struct port_compiled copy = *x;
    switch (copy.kind) {
    case PORT_COMPILED_ORDINARY:
        copy.ordinary.first = plan_clone(&copy.ordinary.first);
        copy.ordinary.second = source_map_clone(&copy.ordinary.second);
        break;
    case PORT_COMPILED_COLLECTION:
        copy.collection = compiled_collection_clone(&copy.collection);
        break;
    default:
        break;
    }
    return copy;
}
bool port_compiled_equal(const struct port_compiled *a, const struct port_compiled *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PORT_COMPILED_ORDINARY:
        return plan_equal(&a->ordinary.first, &b->ordinary.first) && source_map_equal(&a->ordinary.second, &b->ordinary.second);
    case PORT_COMPILED_COLLECTION:
        return compiled_collection_equal(&a->collection, &b->collection);
    default:
        return true;
    }
}
int port_compiled_compare(const struct port_compiled *a, const struct port_compiled *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PORT_COMPILED_ORDINARY: {
        int order = plan_compare(&a->ordinary.first, &b->ordinary.first);
        return order ? order : source_map_compare(&a->ordinary.second, &b->ordinary.second);
    }
    case PORT_COMPILED_COLLECTION: {
        return compiled_collection_compare(&a->collection, &b->collection);
    }
    default:
        return 0;
    }
}
struct use_location_list use_location_list_clone(struct use_location_list x) {
    struct use_location_list copy = COPY(x);
    EACH (item, copy) *item = use_location_clone(item);
    return copy;
}
bool use_location_list_equal(struct use_location_list a, struct use_location_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(use_location_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int use_location_list_compare(struct use_location_list a, struct use_location_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = use_location_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_locations component_locations_clone(const struct component_locations *x) {
    struct component_locations copy = *x;
    copy.paths = slice_list_clone(copy.paths);
    copy.ranges = use_location_list_clone(copy.ranges);
    return copy;
}
bool component_locations_equal(const struct component_locations *a, const struct component_locations *b) {
    return slice_list_equal(a->paths, b->paths) && use_location_list_equal(a->ranges, b->ranges);
}
int component_locations_compare(const struct component_locations *a, const struct component_locations *b) {
    int order = slice_list_compare(a->paths, b->paths);
    return order ? order : use_location_list_compare(a->ranges, b->ranges);
}
struct use_location use_location_clone(const struct use_location *x) {
    struct use_location copy = *x;
    copy.enclosing = u32_u32_x2_pair_list_option_clone(copy.enclosing);
    return copy;
}
bool use_location_equal(const struct use_location *a, const struct use_location *b) {
    return u32_u32_x2_pair_equal(&a->call, &b->call) && u32_u32_x2_pair_list_option_equal(a->enclosing, b->enclosing);
}
int use_location_compare(const struct use_location *a, const struct use_location *b) {
    int order = u32_u32_x2_pair_compare(&a->call, &b->call);
    return order ? order : u32_u32_x2_pair_list_option_compare(a->enclosing, b->enclosing);
}
struct active_policy active_policy_clone(const struct active_policy *x) {
    return *x;
}
bool active_policy_equal(const struct active_policy *a, const struct active_policy *b) {
    return slice_equal(a->root, b->root) && a->max_file_bytes == b->max_file_bytes && a->max_total_read_bytes == b->max_total_read_bytes && a->total_read_bytes == b->total_read_bytes;
}
int active_policy_compare(const struct active_policy *a, const struct active_policy *b) {
    int order = slice_compare(a->root, b->root);
    if (!order) order = (a->max_file_bytes > b->max_file_bytes) - (a->max_file_bytes < b->max_file_bytes);
    if (!order) order = (a->max_total_read_bytes > b->max_total_read_bytes) - (a->max_total_read_bytes < b->max_total_read_bytes);
    return order ? order : (a->total_read_bytes > b->total_read_bytes) - (a->total_read_bytes < b->total_read_bytes);
}
struct active_policy_option active_policy_option_clone(struct active_policy_option x) {
    return x;
}
bool active_policy_option_equal(struct active_policy_option a, struct active_policy_option b) {
    return a.some == b.some && (!a.some || active_policy_equal(&a.value, &b.value));
}
int active_policy_option_compare(struct active_policy_option a, struct active_policy_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return active_policy_compare(&a.value, &b.value);
}
struct retained_kept retained_kept_clone(const struct retained_kept *x) {
    struct retained_kept copy = *x;
    copy.file = ast_file_clone(&copy.file);
    copy.strings = SHARE(copy.strings);
    copy.types = types_clone(&copy.types);
    copy.expanded = expanded_clone(&copy.expanded);
    copy.scan = design_scan_option_clone(copy.scan);
    return copy;
}
bool retained_kept_equal(const struct retained_kept *a, const struct retained_kept *b) {
    return ast_file_equal(&a->file, &b->file) && (a->strings == b->strings || (a->strings && b->strings && strings_strings_equal(a->strings, b->strings))) && a->mapped == b->mapped && types_equal(&a->types, &b->types) && expanded_equal(&a->expanded, &b->expanded) && design_scan_option_equal(a->scan, b->scan);
}
int retained_kept_compare(const struct retained_kept *a, const struct retained_kept *b) {
    int order = ast_file_compare(&a->file, &b->file);
    if (!order) order = (!a->strings || !b->strings ? !!a->strings - !!b->strings : strings_strings_compare(a->strings, b->strings));
    if (!order) order = (a->mapped > b->mapped) - (a->mapped < b->mapped);
    if (!order) order = types_compare(&a->types, &b->types);
    if (!order) order = expanded_compare(&a->expanded, &b->expanded);
    return order ? order : design_scan_option_compare(a->scan, b->scan);
}
struct retained_kept_option retained_kept_option_clone(struct retained_kept_option x) {
    struct retained_kept_option copy = x;
    if (copy.some) copy.value = retained_kept_clone(&copy.value);
    return copy;
}
bool retained_kept_option_equal(struct retained_kept_option a, struct retained_kept_option b) {
    return a.some == b.some && (!a.some || retained_kept_equal(&a.value, &b.value));
}
int retained_kept_option_compare(struct retained_kept_option a, struct retained_kept_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return retained_kept_compare(&a.value, &b.value);
}
struct retention_state retention_state_clone(const struct retention_state *x) {
    struct retention_state copy = *x;
    copy.offered = retained_kept_option_clone(copy.offered);
    copy.kept = retained_kept_option_clone(copy.kept);
    copy.paths = slice_list_clone(copy.paths);
    copy.offered_scan = design_scan_option_clone(copy.offered_scan);
    copy.capture = lower_capture_clone(&copy.capture);
    return copy;
}
bool retention_state_equal(const struct retention_state *a, const struct retention_state *b) {
    return retained_kept_option_equal(a->offered, b->offered) && a->keep == b->keep && retained_kept_option_equal(a->kept, b->kept) && a->reused == b->reused && a->stale == b->stale && slice_list_equal(a->paths, b->paths) && a->stop == b->stop && design_scan_option_equal(a->offered_scan, b->offered_scan) && lower_capture_equal(&a->capture, &b->capture);
}
int retention_state_compare(const struct retention_state *a, const struct retention_state *b) {
    int order = retained_kept_option_compare(a->offered, b->offered);
    if (!order) order = (a->keep > b->keep) - (a->keep < b->keep);
    if (!order) order = retained_kept_option_compare(a->kept, b->kept);
    if (!order) order = (a->reused > b->reused) - (a->reused < b->reused);
    if (!order) order = (a->stale > b->stale) - (a->stale < b->stale);
    if (!order) order = slice_list_compare(a->paths, b->paths);
    if (!order) order = (a->stop > b->stop) - (a->stop < b->stop);
    if (!order) order = design_scan_option_compare(a->offered_scan, b->offered_scan);
    return order ? order : lower_capture_compare(&a->capture, &b->capture);
}
struct retention_state_option retention_state_option_clone(struct retention_state_option x) {
    struct retention_state_option copy = x;
    if (copy.some) copy.value = retention_state_clone(&copy.value);
    return copy;
}
bool retention_state_option_equal(struct retention_state_option a, struct retention_state_option b) {
    return a.some == b.some && (!a.some || retention_state_equal(&a.value, &b.value));
}
int retention_state_option_compare(struct retention_state_option a, struct retention_state_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return retention_state_compare(&a.value, &b.value);
}
struct checked_selection checked_selection_clone(const struct checked_selection *x) {
    struct checked_selection copy = *x;
    copy.manifest = u8_list_clone(copy.manifest);
    copy.whole = ast_file_clone(&copy.whole);
    copy.file = copy.file ? BOX(ast_file_clone(copy.file)) : nullptr;
    return copy;
}
bool checked_selection_equal(const struct checked_selection *a, const struct checked_selection *b) {
    return slice_option_equal(a->target, b->target) && u8_list_equal(a->manifest, b->manifest) && ast_file_equal(&a->whole, &b->whole) && (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file)));
}
int checked_selection_compare(const struct checked_selection *a, const struct checked_selection *b) {
    int order = slice_option_compare(a->target, b->target);
    if (!order) order = u8_list_compare(a->manifest, b->manifest);
    if (!order) order = ast_file_compare(&a->whole, &b->whole);
    return order ? order : (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
}
struct checked_selection_option checked_selection_option_clone(struct checked_selection_option x) {
    struct checked_selection_option copy = x;
    if (copy.some) copy.value = checked_selection_clone(&copy.value);
    return copy;
}
bool checked_selection_option_equal(struct checked_selection_option a, struct checked_selection_option b) {
    return a.some == b.some && (!a.some || checked_selection_equal(&a.value, &b.value));
}
int checked_selection_option_compare(struct checked_selection_option a, struct checked_selection_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return checked_selection_compare(&a.value, &b.value);
}
struct compile_error_list compile_error_list_clone(struct compile_error_list x) {
    struct compile_error_list copy = COPY(x);
    EACH (item, copy) *item = compile_error_clone(item);
    return copy;
}
bool compile_error_list_equal(struct compile_error_list a, struct compile_error_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(compile_error_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int compile_error_list_compare(struct compile_error_list a, struct compile_error_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = compile_error_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct compile_cx compile_cx_clone(const struct compile_cx *x) {
    struct compile_cx copy = *x;
    copy.contract_overlays = slice_slice_map_clone(copy.contract_overlays);
    copy.retention = retention_state_option_clone(copy.retention);
    copy.selected = copy.selected ? BOX(ast_file_clone(copy.selected)) : nullptr;
    copy.checked = checked_selection_option_clone(copy.checked);
    copy.target_warnings = compile_error_list_clone(copy.target_warnings);
    copy.diagnostic_sources = slice_slice_map_option_clone(copy.diagnostic_sources);
    return copy;
}
bool compile_cx_equal(const struct compile_cx *a, const struct compile_cx *b) {
    return slice_slice_map_equal(a->contract_overlays, b->contract_overlays) && slice_slice_pair_option_equal(a->design_overlay, b->design_overlay) && slice_option_equal(a->design_app, b->design_app) && active_policy_option_equal(a->policy, b->policy) && (a->cache == b->cache || (a->cache && b->cache && session_cache_equal(a->cache, b->cache))) && retention_state_option_equal(a->retention, b->retention) && a->authored_test == b->authored_test && a->hostless == b->hostless && slice_option_equal(a->page_target, b->page_target) && (a->selected == b->selected || (a->selected && b->selected && ast_file_equal(a->selected, b->selected))) && checked_selection_option_equal(a->checked, b->checked) && compile_error_list_equal(a->target_warnings, b->target_warnings) && slice_option_equal(a->verification_entry, b->verification_entry) && (a->observed_paths == b->observed_paths || (a->observed_paths && b->observed_paths && slice_list_equal((*a->observed_paths), (*b->observed_paths)))) && slice_slice_map_option_equal(a->diagnostic_sources, b->diagnostic_sources);
}
int compile_cx_compare(const struct compile_cx *a, const struct compile_cx *b) {
    int order = slice_slice_map_compare(a->contract_overlays, b->contract_overlays);
    if (!order) order = slice_slice_pair_option_compare(a->design_overlay, b->design_overlay);
    if (!order) order = slice_option_compare(a->design_app, b->design_app);
    if (!order) order = active_policy_option_compare(a->policy, b->policy);
    if (!order) order = (!a->cache || !b->cache ? !!a->cache - !!b->cache : session_cache_compare(a->cache, b->cache));
    if (!order) order = retention_state_option_compare(a->retention, b->retention);
    if (!order) order = (a->authored_test > b->authored_test) - (a->authored_test < b->authored_test);
    if (!order) order = (a->hostless > b->hostless) - (a->hostless < b->hostless);
    if (!order) order = slice_option_compare(a->page_target, b->page_target);
    if (!order) order = (!a->selected || !b->selected ? !!a->selected - !!b->selected : ast_file_compare(a->selected, b->selected));
    if (!order) order = checked_selection_option_compare(a->checked, b->checked);
    if (!order) order = compile_error_list_compare(a->target_warnings, b->target_warnings);
    if (!order) order = slice_option_compare(a->verification_entry, b->verification_entry);
    if (!order) order = (!a->observed_paths || !b->observed_paths ? !!a->observed_paths - !!b->observed_paths : slice_list_compare((*a->observed_paths), (*b->observed_paths)));
    return order ? order : slice_slice_map_option_compare(a->diagnostic_sources, b->diagnostic_sources);
}
struct preflight_diagnostic_list preflight_diagnostic_list_clone(struct preflight_diagnostic_list x) {
    struct preflight_diagnostic_list copy = COPY(x);
    EACH (item, copy) *item = preflight_diagnostic_clone(item);
    return copy;
}
bool preflight_diagnostic_list_equal(struct preflight_diagnostic_list a, struct preflight_diagnostic_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(preflight_diagnostic_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int preflight_diagnostic_list_compare(struct preflight_diagnostic_list a, struct preflight_diagnostic_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = preflight_diagnostic_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct declaration_refusal declaration_refusal_clone(const struct declaration_refusal *x) {
    struct declaration_refusal copy = *x;
    switch (copy.kind) {
    case DECLARATION_REFUSAL_AT_DECLARATION:
        copy.at_declaration = preflight_diagnostic_list_clone(copy.at_declaration);
        break;
    default:
        break;
    }
    return copy;
}
bool declaration_refusal_equal(const struct declaration_refusal *a, const struct declaration_refusal *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DECLARATION_REFUSAL_AT_USE:
        return slice_equal(a->at_use, b->at_use);
    case DECLARATION_REFUSAL_AT_DECLARATION:
        return preflight_diagnostic_list_equal(a->at_declaration, b->at_declaration);
    default:
        return true;
    }
}
int declaration_refusal_compare(const struct declaration_refusal *a, const struct declaration_refusal *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DECLARATION_REFUSAL_AT_USE: {
        return slice_compare(a->at_use, b->at_use);
    }
    case DECLARATION_REFUSAL_AT_DECLARATION: {
        return preflight_diagnostic_list_compare(a->at_declaration, b->at_declaration);
    }
    default:
        return 0;
    }
}
struct module_operation_list module_operation_list_clone(struct module_operation_list x) {
    struct module_operation_list copy = COPY(x);
    EACH (item, copy) *item = module_operation_clone(item);
    return copy;
}
bool module_operation_list_equal(struct module_operation_list a, struct module_operation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(module_operation_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int module_operation_list_compare(struct module_operation_list a, struct module_operation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = module_operation_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_legacy_setting_map_map slice_slice_legacy_setting_map_map_clone(struct slice_slice_legacy_setting_map_map x) {
    struct slice_slice_legacy_setting_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_legacy_setting_map_clone(item->value);
    }
    return copy;
}
bool slice_slice_legacy_setting_map_map_equal(struct slice_slice_legacy_setting_map_map a, struct slice_slice_legacy_setting_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_legacy_setting_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_legacy_setting_map_map_compare(struct slice_slice_legacy_setting_map_map a, struct slice_slice_legacy_setting_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_legacy_setting_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_requirements_map slice_requirements_map_clone(struct slice_requirements_map x) {
    struct slice_requirements_map copy = COPY(x);
    EACH (item, copy) {
        item->value = requirements_clone(&item->value);
    }
    return copy;
}
bool slice_requirements_map_equal(struct slice_requirements_map a, struct slice_requirements_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && requirements_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_requirements_map_compare(struct slice_requirements_map a, struct slice_requirements_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = requirements_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct module_requirements module_requirements_clone(const struct module_requirements *x) {
    struct module_requirements copy = *x;
    copy.operations = module_operation_list_clone(copy.operations);
    copy.config = slice_slice_legacy_setting_map_map_clone(copy.config);
    copy.slices = slice_requirements_map_clone(copy.slices);
    copy.target_refusals = slice_slice_map_clone(copy.target_refusals);
    copy.target_requirements = slice_requirements_map_clone(copy.target_requirements);
    return copy;
}
bool module_requirements_equal(const struct module_requirements *a, const struct module_requirements *b) {
    return u32_option_equal(a->push_requirement_line, b->push_requirement_line) && module_operation_list_equal(a->operations, b->operations) && slice_slice_legacy_setting_map_map_equal(a->config, b->config) && slice_requirements_map_equal(a->slices, b->slices) && slice_slice_map_equal(a->target_refusals, b->target_refusals) && slice_requirements_map_equal(a->target_requirements, b->target_requirements);
}
int module_requirements_compare(const struct module_requirements *a, const struct module_requirements *b) {
    int order = u32_option_compare(a->push_requirement_line, b->push_requirement_line);
    if (!order) order = module_operation_list_compare(a->operations, b->operations);
    if (!order) order = slice_slice_legacy_setting_map_map_compare(a->config, b->config);
    if (!order) order = slice_requirements_map_compare(a->slices, b->slices);
    if (!order) order = slice_slice_map_compare(a->target_refusals, b->target_refusals);
    return order ? order : slice_requirements_map_compare(a->target_requirements, b->target_requirements);
}
struct preflight_operation_list preflight_operation_list_clone(struct preflight_operation_list x) {
    struct preflight_operation_list copy = COPY(x);
    EACH (item, copy) *item = preflight_operation_clone(item);
    return copy;
}
bool preflight_operation_list_equal(struct preflight_operation_list a, struct preflight_operation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(preflight_operation_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int preflight_operation_list_compare(struct preflight_operation_list a, struct preflight_operation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = preflight_operation_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct interface_requirements interface_requirements_clone(const struct interface_requirements *x) {
    struct interface_requirements copy = *x;
    copy.config = slice_slice_legacy_setting_map_map_clone(copy.config);
    copy.operations = preflight_operation_list_clone(copy.operations);
    return copy;
}
bool interface_requirements_equal(const struct interface_requirements *a, const struct interface_requirements *b) {
    return slice_slice_legacy_setting_map_map_equal(a->config, b->config) && preflight_operation_list_equal(a->operations, b->operations);
}
int interface_requirements_compare(const struct interface_requirements *a, const struct interface_requirements *b) {
    int order = slice_slice_legacy_setting_map_map_compare(a->config, b->config);
    return order ? order : preflight_operation_list_compare(a->operations, b->operations);
}
struct package_requirements package_requirements_clone(const struct package_requirements *x) {
    struct package_requirements copy = *x;
    switch (copy.kind) {
    case PACKAGE_REQUIREMENTS_MODULE:
        copy.module = module_requirements_clone(&copy.module);
        break;
    case PACKAGE_REQUIREMENTS_INTERFACE:
        copy.interface = interface_requirements_clone(&copy.interface);
        break;
    default:
        break;
    }
    return copy;
}
bool package_requirements_equal(const struct package_requirements *a, const struct package_requirements *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PACKAGE_REQUIREMENTS_MODULE:
        return module_requirements_equal(&a->module, &b->module);
    case PACKAGE_REQUIREMENTS_INTERFACE:
        return interface_requirements_equal(&a->interface, &b->interface);
    default:
        return true;
    }
}
int package_requirements_compare(const struct package_requirements *a, const struct package_requirements *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PACKAGE_REQUIREMENTS_MODULE: {
        return module_requirements_compare(&a->module, &b->module);
    }
    case PACKAGE_REQUIREMENTS_INTERFACE: {
        return interface_requirements_compare(&a->interface, &b->interface);
    }
    default:
        return 0;
    }
}
struct package_requirements_option package_requirements_option_clone(struct package_requirements_option x) {
    struct package_requirements_option copy = x;
    if (copy.some) copy.value = package_requirements_clone(&copy.value);
    return copy;
}
bool package_requirements_option_equal(struct package_requirements_option a, struct package_requirements_option b) {
    return a.some == b.some && (!a.some || package_requirements_equal(&a.value, &b.value));
}
int package_requirements_option_compare(struct package_requirements_option a, struct package_requirements_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return package_requirements_compare(&a.value, &b.value);
}
struct endorsed_list endorsed_list_clone(struct endorsed_list x) {
    struct endorsed_list copy = COPY(x);
    return copy;
}
bool endorsed_list_equal(struct endorsed_list a, struct endorsed_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(endorsed_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int endorsed_list_compare(struct endorsed_list a, struct endorsed_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = endorsed_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct declaration_declaration declaration_declaration_clone(const struct declaration_declaration *x) {
    struct declaration_declaration copy = *x;
    copy.file = ast_file_clone(&copy.file);
    copy.requirements = package_requirements_option_clone(copy.requirements);
    copy.implementations = endorsed_list_clone(copy.implementations);
    return copy;
}
bool declaration_declaration_equal(const struct declaration_declaration *a, const struct declaration_declaration *b) {
    return ast_file_equal(&a->file, &b->file) && package_requirements_option_equal(a->requirements, b->requirements) && endorsed_list_equal(a->implementations, b->implementations);
}
int declaration_declaration_compare(const struct declaration_declaration *a, const struct declaration_declaration *b) {
    int order = ast_file_compare(&a->file, &b->file);
    if (!order) order = package_requirements_option_compare(a->requirements, b->requirements);
    return order ? order : endorsed_list_compare(a->implementations, b->implementations);
}
struct declaration_files declaration_files_clone(const struct declaration_files *x) {
    struct declaration_files copy = *x;
    copy.texts = slice_slice_map_clone(copy.texts);
    return copy;
}
bool declaration_files_equal(const struct declaration_files *a, const struct declaration_files *b) {
    return slice_slice_map_equal(a->texts, b->texts) && slice_option_equal(a->boundary, b->boundary);
}
int declaration_files_compare(const struct declaration_files *a, const struct declaration_files *b) {
    int order = slice_slice_map_compare(a->texts, b->texts);
    return order ? order : slice_option_compare(a->boundary, b->boundary);
}
struct endorsed endorsed_clone(const struct endorsed *x) {
    return *x;
}
bool endorsed_equal(const struct endorsed *a, const struct endorsed *b) {
    return slice_equal(a->subpath, b->subpath) && slice_equal(a->file, b->file) && json_equal(a->json, b->json) && slice_equal(a->digest, b->digest);
}
int endorsed_compare(const struct endorsed *a, const struct endorsed *b) {
    int order = slice_compare(a->subpath, b->subpath);
    if (!order) order = slice_compare(a->file, b->file);
    if (!order) order = json_compare(a->json, b->json);
    return order ? order : slice_compare(a->digest, b->digest);
}
struct development_location development_location_clone(const struct development_location *x) {
    return *x;
}
bool development_location_equal(const struct development_location *a, const struct development_location *b) {
    return slice_equal(a->path, b->path) && u32_x2_equal(&a->range, &b->range) && u32_x4_equal(&a->position, &b->position);
}
int development_location_compare(const struct development_location *a, const struct development_location *b) {
    int order = slice_compare(a->path, b->path);
    if (!order) order = u32_x2_compare(&a->range, &b->range);
    return order ? order : u32_x4_compare(&a->position, &b->position);
}
struct u8_u64_pair_development_location_map u8_u64_pair_development_location_map_clone(struct u8_u64_pair_development_location_map x) {
    struct u8_u64_pair_development_location_map copy = COPY(x);
    return copy;
}
bool u8_u64_pair_development_location_map_equal(struct u8_u64_pair_development_location_map a, struct u8_u64_pair_development_location_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_u64_pair_equal(a.at[i].key, b.at[i].key) && development_location_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u8_u64_pair_development_location_map_compare(struct u8_u64_pair_development_location_map a, struct u8_u64_pair_development_location_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_u64_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = development_location_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct development_table development_table_clone(const struct development_table *x) {
    struct development_table copy = *x;
    copy.entries = u8_u64_pair_development_location_map_clone(copy.entries);
    return copy;
}
bool development_table_equal(const struct development_table *a, const struct development_table *b) {
    return u8_x32_equal(&a->plan_digest, &b->plan_digest) && u8_u64_pair_development_location_map_equal(a->entries, b->entries) && slice_option_equal(a->contract_revision, b->contract_revision);
}
int development_table_compare(const struct development_table *a, const struct development_table *b) {
    int order = u8_x32_compare(&a->plan_digest, &b->plan_digest);
    if (!order) order = u8_u64_pair_development_location_map_compare(a->entries, b->entries);
    return order ? order : slice_option_compare(a->contract_revision, b->contract_revision);
}
struct text_replacement text_replacement_clone(const struct text_replacement *x) {
    return *x;
}
bool text_replacement_equal(const struct text_replacement *a, const struct text_replacement *b) {
    return a->start == b->start && a->end == b->end && slice_equal(a->text, b->text);
}
int text_replacement_compare(const struct text_replacement *a, const struct text_replacement *b) {
    int order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    return order ? order : slice_compare(a->text, b->text);
}
struct text_replacement_list text_replacement_list_clone(struct text_replacement_list x) {
    struct text_replacement_list copy = COPY(x);
    return copy;
}
bool text_replacement_list_equal(struct text_replacement_list a, struct text_replacement_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(text_replacement_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int text_replacement_list_compare(struct text_replacement_list a, struct text_replacement_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = text_replacement_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct file_replacement file_replacement_clone(const struct file_replacement *x) {
    struct file_replacement copy = *x;
    copy.replacements = text_replacement_list_clone(copy.replacements);
    return copy;
}
bool file_replacement_equal(const struct file_replacement *a, const struct file_replacement *b) {
    return slice_equal(a->file, b->file) && slice_equal(a->revision, b->revision) && text_replacement_list_equal(a->replacements, b->replacements);
}
int file_replacement_compare(const struct file_replacement *a, const struct file_replacement *b) {
    int order = slice_compare(a->file, b->file);
    if (!order) order = slice_compare(a->revision, b->revision);
    return order ? order : text_replacement_list_compare(a->replacements, b->replacements);
}
struct file_replacement_list file_replacement_list_clone(struct file_replacement_list x) {
    struct file_replacement_list copy = COPY(x);
    EACH (item, copy) *item = file_replacement_clone(item);
    return copy;
}
bool file_replacement_list_equal(struct file_replacement_list a, struct file_replacement_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(file_replacement_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int file_replacement_list_compare(struct file_replacement_list a, struct file_replacement_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = file_replacement_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct diagnostic_fix diagnostic_fix_clone(const struct diagnostic_fix *x) {
    struct diagnostic_fix copy = *x;
    copy.files = file_replacement_list_clone(copy.files);
    return copy;
}
bool diagnostic_fix_equal(const struct diagnostic_fix *a, const struct diagnostic_fix *b) {
    return slice_equal(a->title, b->title) && a->applicability == b->applicability && file_replacement_list_equal(a->files, b->files);
}
int diagnostic_fix_compare(const struct diagnostic_fix *a, const struct diagnostic_fix *b) {
    int order = slice_compare(a->title, b->title);
    if (!order) order = (a->applicability > b->applicability) - (a->applicability < b->applicability);
    return order ? order : file_replacement_list_compare(a->files, b->files);
}
struct related_location_list related_location_list_clone(struct related_location_list x) {
    struct related_location_list copy = COPY(x);
    return copy;
}
bool related_location_list_equal(struct related_location_list a, struct related_location_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(related_location_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int related_location_list_compare(struct related_location_list a, struct related_location_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = related_location_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct compile_error compile_error_clone(const struct compile_error *x) {
    struct compile_error copy = *x;
    copy.related = related_location_list_clone(copy.related);
    return copy;
}
bool compile_error_equal(const struct compile_error *a, const struct compile_error *b) {
    return slice_equal(a->pass, b->pass) && slice_equal(a->id, b->id) && slice_equal(a->message, b->message) && syntax_span_equal(a->span, b->span) && slice_option_equal(a->file, b->file) && related_location_list_equal(a->related, b->related);
}
int compile_error_compare(const struct compile_error *a, const struct compile_error *b) {
    int order = slice_compare(a->pass, b->pass);
    if (!order) order = slice_compare(a->id, b->id);
    if (!order) order = slice_compare(a->message, b->message);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = slice_option_compare(a->file, b->file);
    return order ? order : related_location_list_compare(a->related, b->related);
}
struct diagnostic_fix_list diagnostic_fix_list_clone(struct diagnostic_fix_list x) {
    struct diagnostic_fix_list copy = COPY(x);
    EACH (item, copy) *item = diagnostic_fix_clone(item);
    return copy;
}
bool diagnostic_fix_list_equal(struct diagnostic_fix_list a, struct diagnostic_fix_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(diagnostic_fix_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int diagnostic_fix_list_compare(struct diagnostic_fix_list a, struct diagnostic_fix_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = diagnostic_fix_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct check_diagnostic check_diagnostic_clone(const struct check_diagnostic *x) {
    struct check_diagnostic copy = *x;
    copy.error = compile_error_clone(&copy.error);
    copy.hole = hole_info_option_clone(copy.hole);
    copy.fixes = diagnostic_fix_list_clone(copy.fixes);
    return copy;
}
bool check_diagnostic_equal(const struct check_diagnostic *a, const struct check_diagnostic *b) {
    return compile_error_equal(&a->error, &b->error) && hole_info_option_equal(a->hole, b->hole) && diagnostic_fix_list_equal(a->fixes, b->fixes);
}
int check_diagnostic_compare(const struct check_diagnostic *a, const struct check_diagnostic *b) {
    int order = compile_error_compare(&a->error, &b->error);
    if (!order) order = hole_info_option_compare(a->hole, b->hole);
    return order ? order : diagnostic_fix_list_compare(a->fixes, b->fixes);
}
struct check_diagnostic_list check_diagnostic_list_clone(struct check_diagnostic_list x) {
    struct check_diagnostic_list copy = COPY(x);
    EACH (item, copy) *item = check_diagnostic_clone(item);
    return copy;
}
bool check_diagnostic_list_equal(struct check_diagnostic_list a, struct check_diagnostic_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(check_diagnostic_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int check_diagnostic_list_compare(struct check_diagnostic_list a, struct check_diagnostic_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = check_diagnostic_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct check_report check_report_clone(const struct check_report *x) {
    struct check_report copy = *x;
    copy.diagnostics = check_diagnostic_list_clone(copy.diagnostics);
    copy.files = slice_slice_map_clone(copy.files);
    return copy;
}
bool check_report_equal(const struct check_report *a, const struct check_report *b) {
    return slice_equal(a->file, b->file) && a->ok == b->ok && check_diagnostic_list_equal(a->diagnostics, b->diagnostics) && slice_slice_map_equal(a->files, b->files);
}
int check_report_compare(const struct check_report *a, const struct check_report *b) {
    int order = slice_compare(a->file, b->file);
    if (!order) order = (a->ok > b->ok) - (a->ok < b->ok);
    if (!order) order = check_diagnostic_list_compare(a->diagnostics, b->diagnostics);
    return order ? order : slice_slice_map_compare(a->files, b->files);
}
struct file_fix_cache file_fix_cache_clone(const struct file_fix_cache *x) {
    struct file_fix_cache copy = *x;
    copy.breaks = size_list_clone(copy.breaks);
    copy.retired = size_size_slice_triple_list_option_clone(copy.retired);
    return copy;
}
bool file_fix_cache_equal(const struct file_fix_cache *a, const struct file_fix_cache *b) {
    return size_list_equal(a->breaks, b->breaks) && slice_option_equal(a->revision, b->revision) && size_size_slice_triple_list_option_equal(a->retired, b->retired);
}
int file_fix_cache_compare(const struct file_fix_cache *a, const struct file_fix_cache *b) {
    int order = size_list_compare(a->breaks, b->breaks);
    if (!order) order = slice_option_compare(a->revision, b->revision);
    return order ? order : size_size_slice_triple_list_option_compare(a->retired, b->retired);
}
struct size_prop_code size_prop_code_clone(const struct size_prop_code *x) {
    struct size_prop_code copy = *x;
    copy.tokens = raw_token_list_clone(copy.tokens);
    return copy;
}
bool size_prop_code_equal(const struct size_prop_code *a, const struct size_prop_code *b) {
    return slice_equal(a->text, b->text) && raw_token_list_equal(a->tokens, b->tokens);
}
int size_prop_code_compare(const struct size_prop_code *a, const struct size_prop_code *b) {
    int order = slice_compare(a->text, b->text);
    return order ? order : raw_token_list_compare(a->tokens, b->tokens);
}
struct forma_levels_step forma_levels_step_clone(const struct forma_levels_step *x) {
    return *x;
}
bool forma_levels_step_equal(const struct forma_levels_step *a, const struct forma_levels_step *b) {
    return slice_equal(a->level, b->level) && slice_equal(a->name, b->name);
}
int forma_levels_step_compare(const struct forma_levels_step *a, const struct forma_levels_step *b) {
    int order = slice_compare(a->level, b->level);
    return order ? order : slice_compare(a->name, b->name);
}
struct driver_functions_row driver_functions_row_clone(const struct driver_functions_row *x) {
    return *x;
}
bool driver_functions_row_equal(const struct driver_functions_row *a, const struct driver_functions_row *b) {
    return slice_equal(a->call, b->call) && slice_equal(a->rule, b->rule) && slice_equal(a->example, b->example);
}
int driver_functions_row_compare(const struct driver_functions_row *a, const struct driver_functions_row *b) {
    int order = slice_compare(a->call, b->call);
    if (!order) order = slice_compare(a->rule, b->rule);
    return order ? order : slice_compare(a->example, b->example);
}
struct gallery_shape gallery_shape_clone(const struct gallery_shape *x) {
    return *x;
}
bool gallery_shape_equal(const struct gallery_shape *a, const struct gallery_shape *b) {
    return slice_equal(a->local, b->local) && slice_equal(a->export, b->export) && slice_equal(a->specifier, b->specifier);
}
int gallery_shape_compare(const struct gallery_shape *a, const struct gallery_shape *b) {
    int order = slice_compare(a->local, b->local);
    if (!order) order = slice_compare(a->export, b->export);
    return order ? order : slice_compare(a->specifier, b->specifier);
}
struct gallery_package gallery_package_clone(const struct gallery_package *x) {
    return *x;
}
bool gallery_package_equal(const struct gallery_package *a, const struct gallery_package *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->root, b->root) && (a->json == b->json || (a->json && b->json && json_equal((*a->json), (*b->json))));
}
int gallery_package_compare(const struct gallery_package *a, const struct gallery_package *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->root, b->root);
    return order ? order : (!a->json || !b->json ? !!a->json - !!b->json : json_compare((*a->json), (*b->json)));
}
struct gallery_source gallery_source_clone(const struct gallery_source *x) {
    struct gallery_source copy = *x;
    copy.lines = size_u32_u32_triple_list_clone(copy.lines);
    copy.uses = u32_slice_pair_list_clone(copy.uses);
    return copy;
}
bool gallery_source_equal(const struct gallery_source *a, const struct gallery_source *b) {
    return slice_equal(a->text, b->text) && size_u32_u32_triple_list_equal(a->lines, b->lines) && u32_slice_pair_list_equal(a->uses, b->uses);
}
int gallery_source_compare(const struct gallery_source *a, const struct gallery_source *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = size_u32_u32_triple_list_compare(a->lines, b->lines);
    return order ? order : u32_slice_pair_list_compare(a->uses, b->uses);
}
struct fetch_grants fetch_grants_clone(const struct fetch_grants *x) {
    struct fetch_grants copy = *x;
    copy.lines = slice_list_clone(copy.lines);
    return copy;
}
bool fetch_grants_equal(const struct fetch_grants *a, const struct fetch_grants *b) {
    return syntax_span_equal(a->span, b->span) && slice_list_equal(a->lines, b->lines);
}
int fetch_grants_compare(const struct fetch_grants *a, const struct fetch_grants *b) {
    int order = syntax_span_compare(a->span, b->span);
    return order ? order : slice_list_compare(a->lines, b->lines);
}
struct grants_device grants_device_clone(const struct grants_device *x) {
    struct grants_device copy = *x;
    copy.sources = slice_list_clone(copy.sources);
    copy.commands = slice_list_clone(copy.commands);
    return copy;
}
bool grants_device_equal(const struct grants_device *a, const struct grants_device *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->without, b->without) && slice_list_equal(a->sources, b->sources) && slice_list_equal(a->commands, b->commands) && slice_equal(a->purpose, b->purpose);
}
int grants_device_compare(const struct grants_device *a, const struct grants_device *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->without, b->without);
    if (!order) order = slice_list_compare(a->sources, b->sources);
    if (!order) order = slice_list_compare(a->commands, b->commands);
    return order ? order : slice_compare(a->purpose, b->purpose);
}
struct lit lit_clone(const struct lit *x) {
    return *x;
}
bool lit_equal(const struct lit *a, const struct lit *b) {
    return slice_equal(a->text, b->text) && a->joined == b->joined && a->grant == b->grant;
}
int lit_compare(const struct lit *a, const struct lit *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = (a->joined > b->joined) - (a->joined < b->joined);
    return order ? order : (a->grant > b->grant) - (a->grant < b->grant);
}
struct paren paren_clone(const struct paren *x) {
    return *x;
}
bool paren_equal(const struct paren *a, const struct paren *b) {
    return a->control == b->control && a->joins == b->joins;
}
int paren_compare(const struct paren *a, const struct paren *b) {
    int order = (a->control > b->control) - (a->control < b->control);
    return order ? order : (a->joins > b->joins) - (a->joins < b->joins);
}
struct u32_u32_u32_option_image_sources_part_tuple_set u32_u32_u32_option_image_sources_part_tuple_set_clone(struct u32_u32_u32_option_image_sources_part_tuple_set x) {
    struct u32_u32_u32_option_image_sources_part_tuple_set copy = COPY(x);
    return copy;
}
bool u32_u32_u32_option_image_sources_part_tuple_set_equal(struct u32_u32_u32_option_image_sources_part_tuple_set a, struct u32_u32_u32_option_image_sources_part_tuple_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_u32_option_image_sources_part_tuple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_u32_option_image_sources_part_tuple_set_compare(struct u32_u32_u32_option_image_sources_part_tuple_set a, struct u32_u32_u32_option_image_sources_part_tuple_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_u32_option_image_sources_part_tuple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct image_sources_sources image_sources_sources_clone(const struct image_sources_sources *x) {
    struct image_sources_sources copy = *x;
    copy.seen = u32_u32_u32_option_image_sources_part_tuple_set_clone(copy.seen);
    return copy;
}
bool image_sources_sources_equal(const struct image_sources_sources *a, const struct image_sources_sources *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && u32_u32_u32_option_image_sources_part_tuple_set_equal(a->seen, b->seen);
}
int image_sources_sources_compare(const struct image_sources_sources *a, const struct image_sources_sources *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    return order ? order : u32_u32_u32_option_image_sources_part_tuple_set_compare(a->seen, b->seen);
}
struct bake_error bake_error_clone(const struct bake_error *x) {
    struct bake_error copy = *x;
    switch (copy.kind) {
    case BAKE_ERROR_RUNNER:
        copy.runner = bake_run_error_clone(&copy.runner);
        break;
    default:
        break;
    }
    return copy;
}
bool bake_error_equal(const struct bake_error *a, const struct bake_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BAKE_ERROR_RUNNER:
        return bake_run_error_equal(&a->runner, &b->runner);
    case BAKE_ERROR_LINT:
        return slice_equal(a->lint.id, b->lint.id) && slice_equal(a->lint.message, b->lint.message) && u32_option_equal(a->lint.site, b->lint.site);
    default:
        return true;
    }
}
int bake_error_compare(const struct bake_error *a, const struct bake_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BAKE_ERROR_RUNNER: {
        return bake_run_error_compare(&a->runner, &b->runner);
    }
    case BAKE_ERROR_LINT: {
        int order = slice_compare(a->lint.id, b->lint.id);
        if (!order) order = slice_compare(a->lint.message, b->lint.message);
        return order ? order : u32_option_compare(a->lint.site, b->lint.site);
    }
    default:
        return 0;
    }
}
struct related_location related_location_clone(const struct related_location *x) {
    return *x;
}
bool related_location_equal(const struct related_location *a, const struct related_location *b) {
    return syntax_span_equal(a->span, b->span) && slice_option_equal(a->file, b->file) && slice_equal(a->note, b->note);
}
int related_location_compare(const struct related_location *a, const struct related_location *b) {
    int order = syntax_span_compare(a->span, b->span);
    if (!order) order = slice_option_compare(a->file, b->file);
    return order ? order : slice_compare(a->note, b->note);
}
struct checked_diagnostics checked_diagnostics_clone(const struct checked_diagnostics *x) {
    struct checked_diagnostics copy = *x;
    copy.holes = u32_u32_u32_u32_tuple_hole_info_map_clone(copy.holes);
    copy.texts = slice_slice_map_clone(copy.texts);
    return copy;
}
bool checked_diagnostics_equal(const struct checked_diagnostics *a, const struct checked_diagnostics *b) {
    return u32_u32_u32_u32_tuple_hole_info_map_equal(a->holes, b->holes) && slice_slice_map_equal(a->texts, b->texts);
}
int checked_diagnostics_compare(const struct checked_diagnostics *a, const struct checked_diagnostics *b) {
    int order = u32_u32_u32_u32_tuple_hole_info_map_compare(a->holes, b->holes);
    return order ? order : slice_slice_map_compare(a->texts, b->texts);
}
struct path_mode path_mode_clone(const struct path_mode *x) {
    return *x;
}
bool path_mode_equal(const struct path_mode *a, const struct path_mode *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PATH_MODE_COMPILE:
        return a->compile == b->compile;
    case PATH_MODE_CHECK:
        return (a->check == b->check || (a->check && b->check && checked_diagnostics_equal(a->check, b->check)));
    default:
        return true;
    }
}
int path_mode_compare(const struct path_mode *a, const struct path_mode *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PATH_MODE_COMPILE: {
        return (a->compile > b->compile) - (a->compile < b->compile);
    }
    case PATH_MODE_CHECK: {
        return (!a->check || !b->check ? !!a->check - !!b->check : checked_diagnostics_compare(a->check, b->check));
    }
    default:
        return 0;
    }
}
struct manifest manifest_clone(const struct manifest *x) {
    return *x;
}
bool manifest_equal(const struct manifest *a, const struct manifest *b) {
    return json_equal(a->json, b->json) && slice_equal(a->id, b->id) && slice_equal(a->name, b->name) && a->declared == b->declared;
}
int manifest_compare(const struct manifest *a, const struct manifest *b) {
    int order = json_compare(a->json, b->json);
    if (!order) order = slice_compare(a->id, b->id);
    if (!order) order = slice_compare(a->name, b->name);
    return order ? order : (a->declared > b->declared) - (a->declared < b->declared);
}
struct event_stream event_stream_clone(const struct event_stream *x) {
    return *x;
}
bool event_stream_equal(const struct event_stream *a, const struct event_stream *b) {
    return slice_equal(a->on_event, b->on_event) && slice_option_equal(a->on_open, b->on_open) && slice_option_equal(a->on_end, b->on_end) && u64_option_equal(a->idle_ms, b->idle_ms) && a->reconnect == b->reconnect;
}
int event_stream_compare(const struct event_stream *a, const struct event_stream *b) {
    int order = slice_compare(a->on_event, b->on_event);
    if (!order) order = slice_option_compare(a->on_open, b->on_open);
    if (!order) order = slice_option_compare(a->on_end, b->on_end);
    if (!order) order = u64_option_compare(a->idle_ms, b->idle_ms);
    return order ? order : (a->reconnect > b->reconnect) - (a->reconnect < b->reconnect);
}
struct captured_manifest captured_manifest_clone(struct captured_manifest x) {
    struct captured_manifest copy = x;
    copy.bytes = u8_list_option_clone(copy.bytes);
    return copy;
}
bool captured_manifest_equal(struct captured_manifest a, struct captured_manifest b) {
    return u8_list_option_equal(a.bytes, b.bytes) && a.generated == b.generated;
}
int captured_manifest_compare(struct captured_manifest a, struct captured_manifest b) {
    int order = u8_list_option_compare(a.bytes, b.bytes);
    return order ? order : (a.generated > b.generated) - (a.generated < b.generated);
}
struct activity activity_clone(const struct activity *x) {
    return *x;
}
bool activity_equal(const struct activity *a, const struct activity *b) {
    return slice_equal(a->kind, b->kind) && slice_option_equal(a->title, b->title) && slice_option_equal(a->description, b->description) && slice_equal(a->component, b->component) && slice_equal(a->state, b->state) && json_equal(a->preview, b->preview) && a->push == b->push && a->frequent == b->frequent;
}
int activity_compare(const struct activity *a, const struct activity *b) {
    int order = slice_compare(a->kind, b->kind);
    if (!order) order = slice_option_compare(a->title, b->title);
    if (!order) order = slice_option_compare(a->description, b->description);
    if (!order) order = slice_compare(a->component, b->component);
    if (!order) order = slice_compare(a->state, b->state);
    if (!order) order = json_compare(a->preview, b->preview);
    if (!order) order = (a->push > b->push) - (a->push < b->push);
    return order ? order : (a->frequent > b->frequent) - (a->frequent < b->frequent);
}
struct auth_manifest auth_manifest_clone(const struct auth_manifest *x) {
    struct auth_manifest copy = *x;
    copy.scopes = slice_list_clone(copy.scopes);
    return copy;
}
bool auth_manifest_equal(const struct auth_manifest *a, const struct auth_manifest *b) {
    return a->password == b->password && slice_equal(a->issuer, b->issuer) && slice_equal(a->authorization_endpoint, b->authorization_endpoint) && slice_equal(a->token_endpoint, b->token_endpoint) && slice_option_equal(a->user_info_endpoint, b->user_info_endpoint) && slice_slice_pair_option_equal(a->apple_client, b->apple_client) && slice_equal(a->client_id, b->client_id) && slice_list_equal(a->scopes, b->scopes) && slice_equal(a->callback, b->callback) && slice_equal(a->secret, b->secret);
}
int auth_manifest_compare(const struct auth_manifest *a, const struct auth_manifest *b) {
    int order = (a->password > b->password) - (a->password < b->password);
    if (!order) order = slice_compare(a->issuer, b->issuer);
    if (!order) order = slice_compare(a->authorization_endpoint, b->authorization_endpoint);
    if (!order) order = slice_compare(a->token_endpoint, b->token_endpoint);
    if (!order) order = slice_option_compare(a->user_info_endpoint, b->user_info_endpoint);
    if (!order) order = slice_slice_pair_option_compare(a->apple_client, b->apple_client);
    if (!order) order = slice_compare(a->client_id, b->client_id);
    if (!order) order = slice_list_compare(a->scopes, b->scopes);
    if (!order) order = slice_compare(a->callback, b->callback);
    return order ? order : slice_compare(a->secret, b->secret);
}
struct web_client web_client_clone(const struct web_client *x) {
    return *x;
}
bool web_client_equal(const struct web_client *a, const struct web_client *b) {
    return slice_equal(a->client_id, b->client_id) && slice_equal(a->resource, b->resource) && slice_equal(a->origin, b->origin);
}
int web_client_compare(const struct web_client *a, const struct web_client *b) {
    int order = slice_compare(a->client_id, b->client_id);
    if (!order) order = slice_compare(a->resource, b->resource);
    return order ? order : slice_compare(a->origin, b->origin);
}
struct auth_manifest_option auth_manifest_option_clone(struct auth_manifest_option x) {
    struct auth_manifest_option copy = x;
    if (copy.some) copy.value = auth_manifest_clone(&copy.value);
    return copy;
}
bool auth_manifest_option_equal(struct auth_manifest_option a, struct auth_manifest_option b) {
    return a.some == b.some && (!a.some || auth_manifest_equal(&a.value, &b.value));
}
int auth_manifest_option_compare(struct auth_manifest_option a, struct auth_manifest_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return auth_manifest_compare(&a.value, &b.value);
}
struct web_client_list web_client_list_clone(struct web_client_list x) {
    struct web_client_list copy = COPY(x);
    return copy;
}
bool web_client_list_equal(struct web_client_list a, struct web_client_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(web_client_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int web_client_list_compare(struct web_client_list a, struct web_client_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = web_client_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct web_auth web_auth_clone(const struct web_auth *x) {
    struct web_auth copy = *x;
    copy.pkce = auth_manifest_option_clone(copy.pkce);
    copy.additional_clients = web_client_list_clone(copy.additional_clients);
    return copy;
}
bool web_auth_equal(const struct web_auth *a, const struct web_auth *b) {
    return auth_manifest_option_equal(a->pkce, b->pkce) && web_client_list_equal(a->additional_clients, b->additional_clients) && slice_equal(a->origin, b->origin) && slice_equal(a->issuer, b->issuer) && slice_equal(a->session, b->session) && slice_equal(a->sign_in, b->sign_in) && slice_equal(a->sign_out, b->sign_out);
}
int web_auth_compare(const struct web_auth *a, const struct web_auth *b) {
    int order = auth_manifest_option_compare(a->pkce, b->pkce);
    if (!order) order = web_client_list_compare(a->additional_clients, b->additional_clients);
    if (!order) order = slice_compare(a->origin, b->origin);
    if (!order) order = slice_compare(a->issuer, b->issuer);
    if (!order) order = slice_compare(a->session, b->session);
    if (!order) order = slice_compare(a->sign_in, b->sign_in);
    return order ? order : slice_compare(a->sign_out, b->sign_out);
}
struct slice_schema_rule_map slice_schema_rule_map_clone(struct slice_schema_rule_map x) {
    struct slice_schema_rule_map copy = COPY(x);
    return copy;
}
bool slice_schema_rule_map_equal(struct slice_schema_rule_map a, struct slice_schema_rule_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && schema_rule_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_schema_rule_map_compare(struct slice_schema_rule_map a, struct slice_schema_rule_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = schema_rule_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct schema schema_clone(const struct schema *x) {
    struct schema copy = *x;
    copy.properties = slice_schema_rule_map_clone(copy.properties);
    copy.definitions = slice_schema_rule_map_clone(copy.definitions);
    return copy;
}
bool schema_equal(const struct schema *a, const struct schema *b) {
    return slice_schema_rule_map_equal(a->properties, b->properties) && slice_schema_rule_map_equal(a->definitions, b->definitions) && json_equal(a->root, b->root);
}
int schema_compare(const struct schema *a, const struct schema *b) {
    int order = slice_schema_rule_map_compare(a->properties, b->properties);
    if (!order) order = slice_schema_rule_map_compare(a->definitions, b->definitions);
    return order ? order : json_compare(a->root, b->root);
}
struct schema_rule schema_rule_clone(const struct schema_rule *x) {
    return *x;
}
bool schema_rule_equal(const struct schema_rule *a, const struct schema_rule *b) {
    return slice_equal(a->raw, b->raw) && json_option_equal(a->parsed, b->parsed);
}
int schema_rule_compare(const struct schema_rule *a, const struct schema_rule *b) {
    int order = slice_compare(a->raw, b->raw);
    return order ? order : json_option_compare(a->parsed, b->parsed);
}
struct schema_pattern schema_pattern_clone(const struct schema_pattern *x) {
    struct schema_pattern copy = *x;
    copy.forbidden = regex_ref_list_clone(copy.forbidden);
    return copy;
}
bool schema_pattern_equal(const struct schema_pattern *a, const struct schema_pattern *b) {
    return a->positive == b->positive && regex_ref_list_equal(a->forbidden, b->forbidden);
}
int schema_pattern_compare(const struct schema_pattern *a, const struct schema_pattern *b) {
    int order = 0;
    return order ? order : regex_ref_list_compare(a->forbidden, b->forbidden);
}
struct watch_entry watch_entry_clone(const struct watch_entry *x) {
    struct watch_entry copy = *x;
    copy.sync = slice_list_clone(copy.sync);
    return copy;
}
bool watch_entry_equal(const struct watch_entry *a, const struct watch_entry *b) {
    return slice_equal(a->source, b->source) && slice_equal(a->component, b->component) && slice_list_equal(a->sync, b->sync);
}
int watch_entry_compare(const struct watch_entry *a, const struct watch_entry *b) {
    int order = slice_compare(a->source, b->source);
    if (!order) order = slice_compare(a->component, b->component);
    return order ? order : slice_list_compare(a->sync, b->sync);
}
struct widgets_parameter_list widgets_parameter_list_clone(struct widgets_parameter_list x) {
    struct widgets_parameter_list copy = COPY(x);
    EACH (item, copy) *item = widgets_parameter_clone(item);
    return copy;
}
bool widgets_parameter_list_equal(struct widgets_parameter_list a, struct widgets_parameter_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(widgets_parameter_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int widgets_parameter_list_compare(struct widgets_parameter_list a, struct widgets_parameter_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = widgets_parameter_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct configuration configuration_clone(const struct configuration *x) {
    struct configuration copy = *x;
    copy.parameters = widgets_parameter_list_clone(copy.parameters);
    return copy;
}
bool configuration_equal(const struct configuration *a, const struct configuration *b) {
    return slice_equal(a->title, b->title) && slice_option_equal(a->description, b->description) && widgets_parameter_list_equal(a->parameters, b->parameters);
}
int configuration_compare(const struct configuration *a, const struct configuration *b) {
    int order = slice_compare(a->title, b->title);
    if (!order) order = slice_option_compare(a->description, b->description);
    return order ? order : widgets_parameter_list_compare(a->parameters, b->parameters);
}
struct configuration_option configuration_option_clone(struct configuration_option x) {
    struct configuration_option copy = x;
    if (copy.some) copy.value = configuration_clone(&copy.value);
    return copy;
}
bool configuration_option_equal(struct configuration_option a, struct configuration_option b) {
    return a.some == b.some && (!a.some || configuration_equal(&a.value, &b.value));
}
int configuration_option_compare(struct configuration_option a, struct configuration_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return configuration_compare(&a.value, &b.value);
}
struct widget widget_clone(const struct widget *x) {
    struct widget copy = *x;
    copy.families = slice_list_clone(copy.families);
    copy.watch_families = slice_list_clone(copy.watch_families);
    copy.configuration = configuration_option_clone(copy.configuration);
    return copy;
}
bool widget_equal(const struct widget *a, const struct widget *b) {
    return slice_equal(a->kind, b->kind) && slice_option_equal(a->title, b->title) && slice_option_equal(a->description, b->description) && slice_list_equal(a->families, b->families) && slice_list_equal(a->watch_families, b->watch_families) && slice_equal(a->component, b->component) && slice_equal(a->props, b->props) && slice_equal(a->refresh, b->refresh) && a->requires_secrets == b->requires_secrets && json_equal(a->preview, b->preview) && configuration_option_equal(a->configuration, b->configuration);
}
int widget_compare(const struct widget *a, const struct widget *b) {
    int order = slice_compare(a->kind, b->kind);
    if (!order) order = slice_option_compare(a->title, b->title);
    if (!order) order = slice_option_compare(a->description, b->description);
    if (!order) order = slice_list_compare(a->families, b->families);
    if (!order) order = slice_list_compare(a->watch_families, b->watch_families);
    if (!order) order = slice_compare(a->component, b->component);
    if (!order) order = slice_compare(a->props, b->props);
    if (!order) order = slice_compare(a->refresh, b->refresh);
    if (!order) order = (a->requires_secrets > b->requires_secrets) - (a->requires_secrets < b->requires_secrets);
    if (!order) order = json_compare(a->preview, b->preview);
    return order ? order : configuration_option_compare(a->configuration, b->configuration);
}
struct widgets_parameter widgets_parameter_clone(const struct widgets_parameter *x) {
    struct widgets_parameter copy = *x;
    copy.values = slice_slice_pair_list_clone(copy.values);
    return copy;
}
bool widgets_parameter_equal(const struct widgets_parameter *a, const struct widgets_parameter *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->title, b->title) && slice_slice_pair_list_equal(a->values, b->values) && slice_equal(a->default_, b->default_);
}
int widgets_parameter_compare(const struct widgets_parameter *a, const struct widgets_parameter *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->title, b->title);
    if (!order) order = slice_slice_pair_list_compare(a->values, b->values);
    return order ? order : slice_compare(a->default_, b->default_);
}
struct collection_sites collection_sites_clone(const struct collection_sites *x) {
    struct collection_sites copy = *x;
    copy.calls = syntax_span_list_clone(copy.calls);
    return copy;
}
bool collection_sites_equal(const struct collection_sites *a, const struct collection_sites *b) {
    return syntax_span_equal(a->declaration, b->declaration) && syntax_span_list_equal(a->calls, b->calls);
}
int collection_sites_compare(const struct collection_sites *a, const struct collection_sites *b) {
    int order = syntax_span_compare(a->declaration, b->declaration);
    return order ? order : syntax_span_list_compare(a->calls, b->calls);
}
struct package_step package_step_clone(const struct package_step *x) {
    return *x;
}
bool package_step_equal(const struct package_step *a, const struct package_step *b) {
    return slice_equal(a->specifier, b->specifier) && a->view == b->view && a->from_app == b->from_app && slice_equal(a->within, b->within);
}
int package_step_compare(const struct package_step *a, const struct package_step *b) {
    int order = slice_compare(a->specifier, b->specifier);
    if (!order) order = (a->view > b->view) - (a->view < b->view);
    if (!order) order = (a->from_app > b->from_app) - (a->from_app < b->from_app);
    return order ? order : slice_compare(a->within, b->within);
}
struct package_step_list package_step_list_clone(struct package_step_list x) {
    struct package_step_list copy = COPY(x);
    return copy;
}
bool package_step_list_equal(struct package_step_list a, struct package_step_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(package_step_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int package_step_list_compare(struct package_step_list a, struct package_step_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = package_step_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct provider_identity provider_identity_clone(const struct provider_identity *x) {
    return *x;
}
bool provider_identity_equal(const struct provider_identity *a, const struct provider_identity *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->digest, b->digest);
}
int provider_identity_compare(const struct provider_identity *a, const struct provider_identity *b) {
    int order = slice_compare(a->name, b->name);
    return order ? order : slice_compare(a->digest, b->digest);
}
struct provider_identity_option provider_identity_option_clone(struct provider_identity_option x) {
    return x;
}
bool provider_identity_option_equal(struct provider_identity_option a, struct provider_identity_option b) {
    return a.some == b.some && (!a.some || provider_identity_equal(&a.value, &b.value));
}
int provider_identity_option_compare(struct provider_identity_option a, struct provider_identity_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return provider_identity_compare(&a.value, &b.value);
}
struct web_provider web_provider_clone(const struct web_provider *x) {
    return *x;
}
bool web_provider_equal(const struct web_provider *a, const struct web_provider *b) {
    return provider_identity_equal(&a->identity, &b->identity) && slice_equal(a->file, b->file) && json_equal(a->declaration, b->declaration);
}
int web_provider_compare(const struct web_provider *a, const struct web_provider *b) {
    int order = provider_identity_compare(&a->identity, &b->identity);
    if (!order) order = slice_compare(a->file, b->file);
    return order ? order : json_compare(a->declaration, b->declaration);
}
struct web_provider_slice_result web_provider_slice_result_clone(const struct web_provider_slice_result *x) {
    return *x;
}
bool web_provider_slice_result_equal(const struct web_provider_slice_result *a, const struct web_provider_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? web_provider_equal(&a->value, &b->value) : slice_equal(a->error, b->error);
}
int web_provider_slice_result_compare(const struct web_provider_slice_result *a, const struct web_provider_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? web_provider_compare(&a->value, &b->value) : slice_compare(a->error, b->error);
}
struct web_provider_slice_result_option web_provider_slice_result_option_clone(struct web_provider_slice_result_option x) {
    return x;
}
bool web_provider_slice_result_option_equal(struct web_provider_slice_result_option a, struct web_provider_slice_result_option b) {
    return a.some == b.some && (!a.some || web_provider_slice_result_equal(&a.value, &b.value));
}
int web_provider_slice_result_option_compare(struct web_provider_slice_result_option a, struct web_provider_slice_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return web_provider_slice_result_compare(&a.value, &b.value);
}
struct saved_package saved_package_clone(const struct saved_package *x) {
    struct saved_package copy = *x;
    copy.operations = slice_set_clone(copy.operations);
    copy.events = slice_slice_pair_set_clone(copy.events);
    copy.path = package_step_list_clone(copy.path);
    copy.implementations = slice_slice_map_clone(copy.implementations);
    return copy;
}
bool saved_package_equal(const struct saved_package *a, const struct saved_package *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->digest, b->digest) && slice_set_equal(a->operations, b->operations) && slice_slice_pair_set_equal(a->events, b->events) && package_step_list_equal(a->path, b->path) && slice_slice_map_equal(a->implementations, b->implementations) && provider_identity_option_equal(a->web_provider, b->web_provider) && web_provider_slice_result_option_equal(a->selected_provider, b->selected_provider) && slice_option_equal(a->owner, b->owner);
}
int saved_package_compare(const struct saved_package *a, const struct saved_package *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->digest, b->digest);
    if (!order) order = slice_set_compare(a->operations, b->operations);
    if (!order) order = slice_slice_pair_set_compare(a->events, b->events);
    if (!order) order = package_step_list_compare(a->path, b->path);
    if (!order) order = slice_slice_map_compare(a->implementations, b->implementations);
    if (!order) order = provider_identity_option_compare(a->web_provider, b->web_provider);
    if (!order) order = web_provider_slice_result_option_compare(a->selected_provider, b->selected_provider);
    return order ? order : slice_option_compare(a->owner, b->owner);
}
struct selected_declaration selected_declaration_clone(const struct selected_declaration *x) {
    struct selected_declaration copy = *x;
    copy.endorsed = endorsed_list_clone(copy.endorsed);
    return copy;
}
bool selected_declaration_equal(const struct selected_declaration *a, const struct selected_declaration *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->file, b->file) && slice_equal(a->root, b->root) && slice_equal(a->version, b->version) && json_equal(a->json, b->json) && slice_equal(a->digest, b->digest) && slice_option_equal(a->owner, b->owner) && endorsed_list_equal(a->endorsed, b->endorsed);
}
int selected_declaration_compare(const struct selected_declaration *a, const struct selected_declaration *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->file, b->file);
    if (!order) order = slice_compare(a->root, b->root);
    if (!order) order = slice_compare(a->version, b->version);
    if (!order) order = json_compare(a->json, b->json);
    if (!order) order = slice_compare(a->digest, b->digest);
    if (!order) order = slice_option_compare(a->owner, b->owner);
    return order ? order : endorsed_list_compare(a->endorsed, b->endorsed);
}
struct apple_only apple_only_clone(const struct apple_only *x) {
    struct apple_only copy = *x;
    copy.hosts = slice_list_slice_pair_clone(&copy.hosts);
    return copy;
}
bool apple_only_equal(const struct apple_only *a, const struct apple_only *b) {
    return slice_list_slice_pair_equal(&a->hosts, &b->hosts) && a->used == b->used && a->site == b->site && slice_equal(a->message, b->message);
}
int apple_only_compare(const struct apple_only *a, const struct apple_only *b) {
    int order = slice_list_slice_pair_compare(&a->hosts, &b->hosts);
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : slice_compare(a->message, b->message);
}
struct known known_clone(const struct known *x) {
    struct known copy = *x;
    copy.scopes = syntax_scope_scope_list_clone(copy.scopes);
    copy.surfaces = slice_list_clone(copy.surfaces);
    copy.shapes = slice_ast_shape_decl_map_clone(copy.shapes);
    copy.field_defaults = slice_slice_pair_field_default_map_clone(copy.field_defaults);
    copy.text_only = slice_set_clone(copy.text_only);
    return copy;
}
bool known_equal(const struct known *a, const struct known *b) {
    return syntax_scope_scope_list_equal(a->scopes, b->scopes) && slice_list_equal(a->surfaces, b->surfaces) && slice_ast_shape_decl_map_equal(a->shapes, b->shapes) && slice_slice_pair_field_default_map_equal(a->field_defaults, b->field_defaults) && slice_set_equal(a->text_only, b->text_only);
}
int known_compare(const struct known *a, const struct known *b) {
    int order = syntax_scope_scope_list_compare(a->scopes, b->scopes);
    if (!order) order = slice_list_compare(a->surfaces, b->surfaces);
    if (!order) order = slice_ast_shape_decl_map_compare(a->shapes, b->shapes);
    if (!order) order = slice_slice_pair_field_default_map_compare(a->field_defaults, b->field_defaults);
    return order ? order : slice_set_compare(a->text_only, b->text_only);
}
struct native_words native_words_clone(const struct native_words *x) {
    return *x;
}
bool native_words_equal(const struct native_words *a, const struct native_words *b) {
    return slice_equal(a->key, b->key) && slice_equal(a->noun, b->noun) && slice_slice_pair_equal(a->written, b->written) && slice_equal(a->refusal, b->refusal) && a->reserved == b->reserved;
}
int native_words_compare(const struct native_words *a, const struct native_words *b) {
    int order = slice_compare(a->key, b->key);
    if (!order) order = slice_compare(a->noun, b->noun);
    if (!order) order = slice_slice_pair_compare(a->written, b->written);
    if (!order) order = slice_compare(a->refusal, b->refusal);
    return order ? order : 0;
}
struct package_view package_view_clone(const struct package_view *x) {
    struct package_view copy = *x;
    copy.binds = slice_list_clone(copy.binds);
    copy.declared = declared_view_clone(&copy.declared);
    return copy;
}
bool package_view_equal(const struct package_view *a, const struct package_view *b) {
    return slice_equal(a->tag, b->tag) && slice_equal(a->extension, b->extension) && slice_equal(a->package, b->package) && a->displayed == b->displayed && slice_list_equal(a->binds, b->binds) && slice_equal(a->agent, b->agent) && declared_view_equal(&a->declared, &b->declared) && syntax_span_option_equal(a->map_user, b->map_user);
}
int package_view_compare(const struct package_view *a, const struct package_view *b) {
    int order = slice_compare(a->tag, b->tag);
    if (!order) order = slice_compare(a->extension, b->extension);
    if (!order) order = slice_compare(a->package, b->package);
    if (!order) order = (a->displayed > b->displayed) - (a->displayed < b->displayed);
    if (!order) order = slice_list_compare(a->binds, b->binds);
    if (!order) order = slice_compare(a->agent, b->agent);
    if (!order) order = declared_view_compare(&a->declared, &b->declared);
    return order ? order : syntax_span_option_compare(a->map_user, b->map_user);
}
struct declaration_error declaration_error_clone(const struct declaration_error *x) {
    return *x;
}
bool declaration_error_equal(const struct declaration_error *a, const struct declaration_error *b) {
    return slice_equal(a->id, b->id) && slice_equal(a->message, b->message);
}
int declaration_error_compare(const struct declaration_error *a, const struct declaration_error *b) {
    int order = slice_compare(a->id, b->id);
    return order ? order : slice_compare(a->message, b->message);
}
struct percentages_property percentages_property_clone(const struct percentages_property *x) {
    struct percentages_property copy = *x;
    copy.edits = slice_set_clone(copy.edits);
    return copy;
}
bool percentages_property_equal(const struct percentages_property *a, const struct percentages_property *b) {
    return diag_range_option_equal(a->range, b->range) && slice_set_equal(a->edits, b->edits);
}
int percentages_property_compare(const struct percentages_property *a, const struct percentages_property *b) {
    int order = diag_range_option_compare(a->range, b->range);
    return order ? order : slice_set_compare(a->edits, b->edits);
}
struct slice_size_pair_option_percentages_property_map slice_size_pair_option_percentages_property_map_clone(struct slice_size_pair_option_percentages_property_map x) {
    struct slice_size_pair_option_percentages_property_map copy = COPY(x);
    EACH (item, copy) {
        item->value = percentages_property_clone(&item->value);
    }
    return copy;
}
bool slice_size_pair_option_percentages_property_map_equal(struct slice_size_pair_option_percentages_property_map a, struct slice_size_pair_option_percentages_property_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_size_pair_option_equal(a.at[i].key, b.at[i].key) && percentages_property_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_size_pair_option_percentages_property_map_compare(struct slice_size_pair_option_percentages_property_map a, struct slice_size_pair_option_percentages_property_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_size_pair_option_compare(a.at[i].key, b.at[i].key);
        if (!order) order = percentages_property_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct repair repair_clone(const struct repair *x) {
    struct repair copy = *x;
    copy.covered = admission_site_set_clone(copy.covered);
    copy.properties = slice_size_pair_option_percentages_property_map_clone(copy.properties);
    return copy;
}
bool repair_equal(const struct repair *a, const struct repair *b) {
    return admission_site_set_equal(a->covered, b->covered) && slice_size_pair_option_percentages_property_map_equal(a->properties, b->properties);
}
int repair_compare(const struct repair *a, const struct repair *b) {
    int order = admission_site_set_compare(a->covered, b->covered);
    return order ? order : slice_size_pair_option_percentages_property_map_compare(a->properties, b->properties);
}
struct preflight_diagnostic preflight_diagnostic_clone(const struct preflight_diagnostic *x) {
    struct preflight_diagnostic copy = *x;
    copy.call = copy.call ? BOX(*copy.call) : nullptr;
    return copy;
}
bool preflight_diagnostic_equal(const struct preflight_diagnostic *a, const struct preflight_diagnostic *b) {
    return slice_equal(a->code, b->code) && slice_equal(a->file, b->file) && slice_equal(a->pointer, b->pointer) && slice_equal(a->remedy, b->remedy) && slice_option_equal(a->name, b->name) && (a->call == b->call || (a->call && b->call && slice_syntax_span_pair_equal(a->call, b->call)));
}
int preflight_diagnostic_compare(const struct preflight_diagnostic *a, const struct preflight_diagnostic *b) {
    int order = slice_compare(a->code, b->code);
    if (!order) order = slice_compare(a->file, b->file);
    if (!order) order = slice_compare(a->pointer, b->pointer);
    if (!order) order = slice_compare(a->remedy, b->remedy);
    if (!order) order = slice_option_compare(a->name, b->name);
    return order ? order : (!a->call || !b->call ? !!a->call - !!b->call : slice_syntax_span_pair_compare(a->call, b->call));
}
struct preflight_operation preflight_operation_clone(const struct preflight_operation *x) {
    struct preflight_operation copy = *x;
    copy.grants = grant_spec_list_clone(copy.grants);
    copy.alternatives = slice_list_clone(copy.alternatives);
    return copy;
}
bool preflight_operation_equal(const struct preflight_operation *a, const struct preflight_operation *b) {
    return slice_equal(a->name, b->name) && grant_spec_list_equal(a->grants, b->grants) && slice_list_equal(a->alternatives, b->alternatives);
}
int preflight_operation_compare(const struct preflight_operation *a, const struct preflight_operation *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = grant_spec_list_compare(a->grants, b->grants);
    return order ? order : slice_list_compare(a->alternatives, b->alternatives);
}
struct module_operation module_operation_clone(const struct module_operation *x) {
    struct module_operation copy = *x;
    copy.operation = preflight_operation_clone(&copy.operation);
    return copy;
}
bool module_operation_equal(const struct module_operation *a, const struct module_operation *b) {
    return preflight_operation_equal(&a->operation, &b->operation) && slice_equal(a->slice, b->slice);
}
int module_operation_compare(const struct module_operation *a, const struct module_operation *b) {
    int order = preflight_operation_compare(&a->operation, &b->operation);
    return order ? order : slice_compare(a->slice, b->slice);
}
struct requirements requirements_clone(const struct requirements *x) {
    struct requirements copy = *x;
    copy.grants = grant_spec_list_clone(copy.grants);
    copy.required_config_keys = slice_list_clone(copy.required_config_keys);
    copy.usage_descriptions = slice_list_clone(copy.usage_descriptions);
    copy.android_permissions = slice_list_clone(copy.android_permissions);
    copy.target_refusals = slice_slice_map_clone(copy.target_refusals);
    return copy;
}
bool requirements_equal(const struct requirements *a, const struct requirements *b) {
    return grant_spec_list_equal(a->grants, b->grants) && slice_list_equal(a->required_config_keys, b->required_config_keys) && slice_list_equal(a->usage_descriptions, b->usage_descriptions) && slice_list_equal(a->android_permissions, b->android_permissions) && slice_slice_map_equal(a->target_refusals, b->target_refusals);
}
int requirements_compare(const struct requirements *a, const struct requirements *b) {
    int order = grant_spec_list_compare(a->grants, b->grants);
    if (!order) order = slice_list_compare(a->required_config_keys, b->required_config_keys);
    if (!order) order = slice_list_compare(a->usage_descriptions, b->usage_descriptions);
    if (!order) order = slice_list_compare(a->android_permissions, b->android_permissions);
    return order ? order : slice_slice_map_compare(a->target_refusals, b->target_refusals);
}
struct legacy_setting legacy_setting_clone(const struct legacy_setting *x) {
    return *x;
}
bool legacy_setting_equal(const struct legacy_setting *a, const struct legacy_setting *b) {
    return json_equal(a->required, b->required) && slice_option_equal(a->missing, b->missing) && slice_equal(a->kind, b->kind);
}
int legacy_setting_compare(const struct legacy_setting *a, const struct legacy_setting *b) {
    int order = json_compare(a->required, b->required);
    if (!order) order = slice_option_compare(a->missing, b->missing);
    return order ? order : slice_compare(a->kind, b->kind);
}
struct package_entry package_entry_clone(const struct package_entry *x) {
    return *x;
}
bool package_entry_equal(const struct package_entry *a, const struct package_entry *b) {
    return slice_equal(a->pointer, b->pointer) && (a->settings == b->settings || (a->settings && b->settings && json_equal((*a->settings), (*b->settings))));
}
int package_entry_compare(const struct package_entry *a, const struct package_entry *b) {
    int order = slice_compare(a->pointer, b->pointer);
    return order ? order : (!a->settings || !b->settings ? !!a->settings - !!b->settings : json_compare((*a->settings), (*b->settings)));
}
struct package_use package_use_clone(const struct package_use *x) {
    struct package_use copy = *x;
    copy.operations = slice_slice_syntax_span_pair_option_map_clone(copy.operations);
    return copy;
}
bool package_use_equal(const struct package_use *a, const struct package_use *b) {
    return slice_equal(a->name, b->name) && (a->metadata == b->metadata || (a->metadata && b->metadata && package_requirements_equal(a->metadata, b->metadata))) && slice_slice_syntax_span_pair_option_map_equal(a->operations, b->operations);
}
int package_use_compare(const struct package_use *a, const struct package_use *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (!a->metadata || !b->metadata ? !!a->metadata - !!b->metadata : package_requirements_compare(a->metadata, b->metadata));
    return order ? order : slice_slice_syntax_span_pair_option_map_compare(a->operations, b->operations);
}
struct issues issues_clone(const struct issues *x) {
    return *x;
}
bool issues_equal(const struct issues *a, const struct issues *b) {
    return slice_equal(a->path, b->path) && (a->diagnostics == b->diagnostics || (a->diagnostics && b->diagnostics && preflight_diagnostic_list_equal((*a->diagnostics), (*b->diagnostics))));
}
int issues_compare(const struct issues *a, const struct issues *b) {
    int order = slice_compare(a->path, b->path);
    return order ? order : (!a->diagnostics || !b->diagnostics ? !!a->diagnostics - !!b->diagnostics : preflight_diagnostic_list_compare((*a->diagnostics), (*b->diagnostics)));
}
struct publication_slot publication_slot_clone(const struct publication_slot *x) {
    return *x;
}
bool publication_slot_equal(const struct publication_slot *a, const struct publication_slot *b) {
    return slice_equal(a->path, b->path) && directory_equal(&a->parent, &b->parent) && directory_equal(&a->directory, &b->directory);
}
int publication_slot_compare(const struct publication_slot *a, const struct publication_slot *b) {
    int order = slice_compare(a->path, b->path);
    if (!order) order = directory_compare(&a->parent, &b->parent);
    return order ? order : directory_compare(&a->directory, &b->directory);
}
struct resolve_origin resolve_origin_clone(const struct resolve_origin *x) {
    return *x;
}
bool resolve_origin_equal(const struct resolve_origin *a, const struct resolve_origin *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case RESOLVE_ORIGIN_PACKAGE:
        return slice_equal(a->package.name, b->package.name) && slice_equal(a->package.version, b->package.version) && slice_equal(a->package.root, b->package.root) && slice_equal(a->package.manifest, b->package.manifest);
    case RESOLVE_ORIGIN_PINNED:
        return slice_equal(a->pinned, b->pinned);
    default:
        return true;
    }
}
int resolve_origin_compare(const struct resolve_origin *a, const struct resolve_origin *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case RESOLVE_ORIGIN_PACKAGE: {
        int order = slice_compare(a->package.name, b->package.name);
        if (!order) order = slice_compare(a->package.version, b->package.version);
        if (!order) order = slice_compare(a->package.root, b->package.root);
        return order ? order : slice_compare(a->package.manifest, b->package.manifest);
    }
    case RESOLVE_ORIGIN_PINNED: {
        return slice_compare(a->pinned, b->pinned);
    }
    default:
        return 0;
    }
}
struct resolve_resolved resolve_resolved_clone(const struct resolve_resolved *x) {
    return *x;
}
bool resolve_resolved_equal(const struct resolve_resolved *a, const struct resolve_resolved *b) {
    return slice_equal(a->key, b->key) && slice_option_equal(a->builtin, b->builtin) && resolve_origin_equal(&a->origin, &b->origin);
}
int resolve_resolved_compare(const struct resolve_resolved *a, const struct resolve_resolved *b) {
    int order = slice_compare(a->key, b->key);
    if (!order) order = slice_option_compare(a->builtin, b->builtin);
    return order ? order : resolve_origin_compare(&a->origin, &b->origin);
}
struct resolve_inputs resolve_inputs_clone(const struct resolve_inputs *x) {
    struct resolve_inputs copy = *x;
    copy.contract_overlays = slice_slice_map_option_clone(copy.contract_overlays);
    return copy;
}
bool resolve_inputs_equal(const struct resolve_inputs *a, const struct resolve_inputs *b) {
    return (a->policy == b->policy || (a->policy && b->policy && active_policy_equal(a->policy, b->policy))) && slice_slice_map_option_equal(a->contract_overlays, b->contract_overlays);
}
int resolve_inputs_compare(const struct resolve_inputs *a, const struct resolve_inputs *b) {
    int order = (!a->policy || !b->policy ? !!a->policy - !!b->policy : active_policy_compare(a->policy, b->policy));
    return order ? order : slice_slice_map_option_compare(a->contract_overlays, b->contract_overlays);
}
struct unreadable unreadable_clone(const struct unreadable *x) {
    return *x;
}
bool unreadable_equal(const struct unreadable *a, const struct unreadable *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case UNREADABLE_PATH:
        return slice_equal(a->path, b->path);
    case UNREADABLE_EXPORT:
        return slice_equal(a->export, b->export);
    default:
        return true;
    }
}
int unreadable_compare(const struct unreadable *a, const struct unreadable *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case UNREADABLE_PATH: {
        return slice_compare(a->path, b->path);
    }
    case UNREADABLE_EXPORT: {
        return slice_compare(a->export, b->export);
    }
    default:
        return 0;
    }
}
struct package_design package_design_clone(const struct package_design *x) {
    return *x;
}
bool package_design_equal(const struct package_design *a, const struct package_design *b) {
    return slice_equal(a->path, b->path) && a->named == b->named && slice_equal(a->name, b->name);
}
int package_design_compare(const struct package_design *a, const struct package_design *b) {
    int order = slice_compare(a->path, b->path);
    if (!order) order = (a->named > b->named) - (a->named < b->named);
    return order ? order : slice_compare(a->name, b->name);
}
struct compile_error_option compile_error_option_clone(struct compile_error_option x) {
    struct compile_error_option copy = x;
    if (copy.some) copy.value = compile_error_clone(&copy.value);
    return copy;
}
bool compile_error_option_equal(struct compile_error_option a, struct compile_error_option b) {
    return a.some == b.some && (!a.some || compile_error_equal(&a.value, &b.value));
}
int compile_error_option_compare(struct compile_error_option a, struct compile_error_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return compile_error_compare(&a.value, &b.value);
}
struct retained_check retained_check_clone(const struct retained_check *x) {
    struct retained_check copy = *x;
    copy.first = compile_error_option_clone(copy.first);
    return copy;
}
bool retained_check_equal(const struct retained_check *a, const struct retained_check *b) {
    return compile_error_option_equal(a->first, b->first) && a->reused == b->reused;
}
int retained_check_compare(const struct retained_check *a, const struct retained_check *b) {
    int order = compile_error_option_compare(a->first, b->first);
    return order ? order : (a->reused > b->reused) - (a->reused < b->reused);
}
struct workspace_policy workspace_policy_clone(const struct workspace_policy *x) {
    return *x;
}
bool workspace_policy_equal(const struct workspace_policy *a, const struct workspace_policy *b) {
    return slice_equal(a->root, b->root) && a->max_file_bytes == b->max_file_bytes && a->max_total_read_bytes == b->max_total_read_bytes;
}
int workspace_policy_compare(const struct workspace_policy *a, const struct workspace_policy *b) {
    int order = slice_compare(a->root, b->root);
    if (!order) order = (a->max_file_bytes > b->max_file_bytes) - (a->max_file_bytes < b->max_file_bytes);
    return order ? order : (a->max_total_read_bytes > b->max_total_read_bytes) - (a->max_total_read_bytes < b->max_total_read_bytes);
}
struct workspace_policy_option workspace_policy_option_clone(struct workspace_policy_option x) {
    return x;
}
bool workspace_policy_option_equal(struct workspace_policy_option a, struct workspace_policy_option b) {
    return a.some == b.some && (!a.some || workspace_policy_equal(&a.value, &b.value));
}
int workspace_policy_option_compare(struct workspace_policy_option a, struct workspace_policy_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return workspace_policy_compare(&a.value, &b.value);
}
struct compile_session compile_session_clone(const struct compile_session *x) {
    struct compile_session copy = *x;
    copy.observed_paths = slice_list_option_clone(copy.observed_paths);
    copy.contract_overlays = slice_slice_map_clone(copy.contract_overlays);
    copy.retained = retained_kept_option_clone(copy.retained);
    copy.cache = session_cache_clone(&copy.cache);
    copy.checked = checked_selection_option_clone(copy.checked);
    copy.target_warnings = compile_error_list_clone(copy.target_warnings);
    return copy;
}
bool compile_session_equal(const struct compile_session *a, const struct compile_session *b) {
    return slice_list_option_equal(a->observed_paths, b->observed_paths) && slice_slice_map_equal(a->contract_overlays, b->contract_overlays) && slice_slice_pair_option_equal(a->design_overlay, b->design_overlay) && workspace_policy_option_equal(a->workspace_policy, b->workspace_policy) && retained_kept_option_equal(a->retained, b->retained) && session_cache_equal(&a->cache, &b->cache) && slice_option_equal(a->target, b->target) && checked_selection_option_equal(a->checked, b->checked) && compile_error_list_equal(a->target_warnings, b->target_warnings) && a->hostless == b->hostless && a->authored_test == b->authored_test;
}
int compile_session_compare(const struct compile_session *a, const struct compile_session *b) {
    int order = slice_list_option_compare(a->observed_paths, b->observed_paths);
    if (!order) order = slice_slice_map_compare(a->contract_overlays, b->contract_overlays);
    if (!order) order = slice_slice_pair_option_compare(a->design_overlay, b->design_overlay);
    if (!order) order = workspace_policy_option_compare(a->workspace_policy, b->workspace_policy);
    if (!order) order = retained_kept_option_compare(a->retained, b->retained);
    if (!order) order = session_cache_compare(&a->cache, &b->cache);
    if (!order) order = slice_option_compare(a->target, b->target);
    if (!order) order = checked_selection_option_compare(a->checked, b->checked);
    if (!order) order = compile_error_list_compare(a->target_warnings, b->target_warnings);
    if (!order) order = (a->hostless > b->hostless) - (a->hostless < b->hostless);
    return order ? order : (a->authored_test > b->authored_test) - (a->authored_test < b->authored_test);
}
struct entry_declaration entry_declaration_clone(const struct entry_declaration *x) {
    struct entry_declaration copy = *x;
    switch (copy.kind) {
    case ENTRY_DECLARATION_WIDGET:
        copy.widget = widget_clone(&copy.widget);
        break;
    case ENTRY_DECLARATION_WATCH:
        copy.watch = watch_entry_clone(&copy.watch);
        break;
    default:
        break;
    }
    return copy;
}
bool entry_declaration_equal(const struct entry_declaration *a, const struct entry_declaration *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ENTRY_DECLARATION_WIDGET:
        return widget_equal(&a->widget, &b->widget);
    case ENTRY_DECLARATION_ACTIVITY:
        return activity_equal(&a->activity, &b->activity);
    case ENTRY_DECLARATION_WATCH:
        return watch_entry_equal(&a->watch, &b->watch);
    default:
        return true;
    }
}
int entry_declaration_compare(const struct entry_declaration *a, const struct entry_declaration *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ENTRY_DECLARATION_WIDGET: {
        return widget_compare(&a->widget, &b->widget);
    }
    case ENTRY_DECLARATION_ACTIVITY: {
        return activity_compare(&a->activity, &b->activity);
    }
    case ENTRY_DECLARATION_WATCH: {
        return watch_entry_compare(&a->watch, &b->watch);
    }
    default:
        return 0;
    }
}
struct driver_snapshot_entry_entry driver_snapshot_entry_entry_clone(const struct driver_snapshot_entry_entry *x) {
    struct driver_snapshot_entry_entry copy = *x;
    copy.declaration = entry_declaration_clone(&copy.declaration);
    copy.plan = plan_clone(&copy.plan);
    return copy;
}
bool driver_snapshot_entry_entry_equal(const struct driver_snapshot_entry_entry *a, const struct driver_snapshot_entry_entry *b) {
    return entry_declaration_equal(&a->declaration, &b->declaration) && plan_equal(&a->plan, &b->plan) && slice_option_equal(a->admission, b->admission);
}
int driver_snapshot_entry_entry_compare(const struct driver_snapshot_entry_entry *a, const struct driver_snapshot_entry_entry *b) {
    int order = entry_declaration_compare(&a->declaration, &b->declaration);
    if (!order) order = plan_compare(&a->plan, &b->plan);
    return order ? order : slice_option_compare(a->admission, b->admission);
}
struct timeline timeline_clone(const struct timeline *x) {
    struct timeline copy = *x;
    copy.resources = slice_list_clone(copy.resources);
    return copy;
}
bool timeline_equal(const struct timeline *a, const struct timeline *b) {
    return slice_equal(a->kind, b->kind) && slice_equal(a->value, b->value) && slice_list_equal(a->resources, b->resources);
}
int timeline_compare(const struct timeline *a, const struct timeline *b) {
    int order = slice_compare(a->kind, b->kind);
    if (!order) order = slice_compare(a->value, b->value);
    return order ? order : slice_list_compare(a->resources, b->resources);
}
struct resolve_origin_list resolve_origin_list_clone(struct resolve_origin_list x) {
    struct resolve_origin_list copy = COPY(x);
    return copy;
}
bool resolve_origin_list_equal(struct resolve_origin_list a, struct resolve_origin_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(resolve_origin_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int resolve_origin_list_compare(struct resolve_origin_list a, struct resolve_origin_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = resolve_origin_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sources_import_list sources_import_list_clone(struct sources_import_list x) {
    struct sources_import_list copy = COPY(x);
    return copy;
}
bool sources_import_list_equal(struct sources_import_list a, struct sources_import_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sources_import_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sources_import_list_compare(struct sources_import_list a, struct sources_import_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sources_import_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sources_package_list sources_package_list_clone(struct sources_package_list x) {
    struct sources_package_list copy = COPY(x);
    return copy;
}
bool sources_package_list_equal(struct sources_package_list a, struct sources_package_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sources_package_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sources_package_list_compare(struct sources_package_list a, struct sources_package_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sources_package_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct manifest_option manifest_option_clone(struct manifest_option x) {
    return x;
}
bool manifest_option_equal(struct manifest_option a, struct manifest_option b) {
    return a.some == b.some && (!a.some || manifest_equal(&a.value, &b.value));
}
int manifest_option_compare(struct manifest_option a, struct manifest_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return manifest_compare(&a.value, &b.value);
}
struct saved_package_list saved_package_list_clone(struct saved_package_list x) {
    struct saved_package_list copy = COPY(x);
    EACH (item, copy) *item = saved_package_clone(item);
    return copy;
}
bool saved_package_list_equal(struct saved_package_list a, struct saved_package_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(saved_package_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int saved_package_list_compare(struct saved_package_list a, struct saved_package_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = saved_package_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_endorsed_list_map size_endorsed_list_map_clone(struct size_endorsed_list_map x) {
    struct size_endorsed_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = endorsed_list_clone(item->value);
    }
    return copy;
}
bool size_endorsed_list_map_equal(struct size_endorsed_list_map a, struct size_endorsed_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && endorsed_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_endorsed_list_map_compare(struct size_endorsed_list_map a, struct size_endorsed_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = endorsed_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_package_view_map slice_package_view_map_clone(struct slice_package_view_map x) {
    struct slice_package_view_map copy = COPY(x);
    EACH (item, copy) {
        item->value = package_view_clone(&item->value);
    }
    return copy;
}
bool slice_package_view_map_equal(struct slice_package_view_map a, struct slice_package_view_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && package_view_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_package_view_map_compare(struct slice_package_view_map a, struct slice_package_view_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = package_view_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sources_sources sources_sources_clone(const struct sources_sources *x) {
    struct sources_sources copy = *x;
    copy.paths = slice_list_clone(copy.paths);
    copy.origins = resolve_origin_list_clone(copy.origins);
    copy.imports = sources_import_list_clone(copy.imports);
    copy.member_owners = syntax_span_slice_pair_list_clone(copy.member_owners);
    copy.packages = sources_package_list_clone(copy.packages);
    copy.consulted = slice_list_clone(copy.consulted);
    copy.digests = slice_list_clone(copy.digests);
    copy.homes = slice_option_list_clone(copy.homes);
    copy.texts = slice_list_clone(copy.texts);
    copy.fetch_grants = copy.fetch_grants ? BOX(fetch_grants_clone(copy.fetch_grants)) : nullptr;
    copy.manifest_bytes = u8_list_clone(copy.manifest_bytes);
    copy.api_bases = slice_slice_map_clone(copy.api_bases);
    copy.package_admission = saved_package_list_clone(copy.package_admission);
    copy.linked_locals = slice_set_clone(copy.linked_locals);
    copy.used_elsewhere = slice_set_clone(copy.used_elsewhere);
    copy.absent_package_designs = slice_set_clone(copy.absent_package_designs);
    copy.endorsed = size_endorsed_list_map_clone(copy.endorsed);
    copy.admitted_watch = copy.admitted_watch ? BOX(ast_file_sources_sources_pair_compile_error_list_result_clone(copy.admitted_watch)) : nullptr;
    copy.selected = copy.selected ? BOX(ast_file_clone(copy.selected)) : nullptr;
    copy.entry_names = scope_kind_slice_pair_slice_map_clone(copy.entry_names);
    copy.views = slice_package_view_map_clone(copy.views);
    copy.motion = motion_site_list_clone(copy.motion);
    copy.var_fallbacks = syntax_span_slice_pair_list_clone(copy.var_fallbacks);
    return copy;
}
bool sources_sources_equal(const struct sources_sources *a, const struct sources_sources *b) {
    return a->allow_web_options == b->allow_web_options && a->hostless == b->hostless && a->watch_entry == b->watch_entry && slice_list_equal(a->paths, b->paths) && resolve_origin_list_equal(a->origins, b->origins) && sources_import_list_equal(a->imports, b->imports) && syntax_span_slice_pair_list_equal(a->member_owners, b->member_owners) && sources_package_list_equal(a->packages, b->packages) && slice_list_equal(a->consulted, b->consulted) && slice_list_equal(a->digests, b->digests) && slice_option_list_equal(a->homes, b->homes) && slice_list_equal(a->texts, b->texts) && manifest_option_equal(a->manifest, b->manifest) && (a->fetch_grants == b->fetch_grants || (a->fetch_grants && b->fetch_grants && fetch_grants_equal(a->fetch_grants, b->fetch_grants))) && u8_list_equal(a->manifest_bytes, b->manifest_bytes) && slice_slice_map_equal(a->api_bases, b->api_bases) && saved_package_list_equal(a->package_admission, b->package_admission) && slice_set_equal(a->linked_locals, b->linked_locals) && slice_set_equal(a->used_elsewhere, b->used_elsewhere) && slice_option_equal(a->platform, b->platform) && slice_set_equal(a->absent_package_designs, b->absent_package_designs) && size_endorsed_list_map_equal(a->endorsed, b->endorsed) && slice_equal(a->admission_importer, b->admission_importer) && slice_equal(a->admission_root, b->admission_root) && (a->admitted_watch == b->admitted_watch || (a->admitted_watch && b->admitted_watch && ast_file_sources_sources_pair_compile_error_list_result_equal(a->admitted_watch, b->admitted_watch))) && (a->selected == b->selected || (a->selected && b->selected && ast_file_equal(a->selected, b->selected))) && scope_kind_slice_pair_slice_map_equal(a->entry_names, b->entry_names) && slice_package_view_map_equal(a->views, b->views) && size_option_equal(a->app_design_source, b->app_design_source) && motion_site_list_equal(a->motion, b->motion) && syntax_span_slice_pair_list_equal(a->var_fallbacks, b->var_fallbacks);
}
int sources_sources_compare(const struct sources_sources *a, const struct sources_sources *b) {
    int order = (a->allow_web_options > b->allow_web_options) - (a->allow_web_options < b->allow_web_options);
    if (!order) order = (a->hostless > b->hostless) - (a->hostless < b->hostless);
    if (!order) order = (a->watch_entry > b->watch_entry) - (a->watch_entry < b->watch_entry);
    if (!order) order = slice_list_compare(a->paths, b->paths);
    if (!order) order = resolve_origin_list_compare(a->origins, b->origins);
    if (!order) order = sources_import_list_compare(a->imports, b->imports);
    if (!order) order = syntax_span_slice_pair_list_compare(a->member_owners, b->member_owners);
    if (!order) order = sources_package_list_compare(a->packages, b->packages);
    if (!order) order = slice_list_compare(a->consulted, b->consulted);
    if (!order) order = slice_list_compare(a->digests, b->digests);
    if (!order) order = slice_option_list_compare(a->homes, b->homes);
    if (!order) order = slice_list_compare(a->texts, b->texts);
    if (!order) order = manifest_option_compare(a->manifest, b->manifest);
    if (!order) order = (!a->fetch_grants || !b->fetch_grants ? !!a->fetch_grants - !!b->fetch_grants : fetch_grants_compare(a->fetch_grants, b->fetch_grants));
    if (!order) order = u8_list_compare(a->manifest_bytes, b->manifest_bytes);
    if (!order) order = slice_slice_map_compare(a->api_bases, b->api_bases);
    if (!order) order = saved_package_list_compare(a->package_admission, b->package_admission);
    if (!order) order = slice_set_compare(a->linked_locals, b->linked_locals);
    if (!order) order = slice_set_compare(a->used_elsewhere, b->used_elsewhere);
    if (!order) order = slice_option_compare(a->platform, b->platform);
    if (!order) order = slice_set_compare(a->absent_package_designs, b->absent_package_designs);
    if (!order) order = size_endorsed_list_map_compare(a->endorsed, b->endorsed);
    if (!order) order = slice_compare(a->admission_importer, b->admission_importer);
    if (!order) order = slice_compare(a->admission_root, b->admission_root);
    if (!order) order = (!a->admitted_watch || !b->admitted_watch ? !!a->admitted_watch - !!b->admitted_watch : ast_file_sources_sources_pair_compile_error_list_result_compare(a->admitted_watch, b->admitted_watch));
    if (!order) order = (!a->selected || !b->selected ? !!a->selected - !!b->selected : ast_file_compare(a->selected, b->selected));
    if (!order) order = scope_kind_slice_pair_slice_map_compare(a->entry_names, b->entry_names);
    if (!order) order = slice_package_view_map_compare(a->views, b->views);
    if (!order) order = size_option_compare(a->app_design_source, b->app_design_source);
    if (!order) order = motion_site_list_compare(a->motion, b->motion);
    return order ? order : syntax_span_slice_pair_list_compare(a->var_fallbacks, b->var_fallbacks);
}
struct sources_import sources_import_clone(const struct sources_import *x) {
    return *x;
}
bool sources_import_equal(const struct sources_import *a, const struct sources_import *b) {
    return syntax_span_equal(a->span, b->span) && a->kind == b->kind && slice_equal(a->name, b->name);
}
int sources_import_compare(const struct sources_import *a, const struct sources_import *b) {
    int order = syntax_span_compare(a->span, b->span);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    return order ? order : slice_compare(a->name, b->name);
}
struct sources_source sources_source_clone(const struct sources_source *x) {
    return *x;
}
bool sources_source_equal(const struct sources_source *a, const struct sources_source *b) {
    return slice_equal(a->path, b->path) && resolve_origin_equal(&a->origin, &b->origin);
}
int sources_source_compare(const struct sources_source *a, const struct sources_source *b) {
    int order = slice_compare(a->path, b->path);
    return order ? order : resolve_origin_compare(&a->origin, &b->origin);
}
struct sources_package sources_package_clone(const struct sources_package *x) {
    return *x;
}
bool sources_package_equal(const struct sources_package *a, const struct sources_package *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->version, b->version) && slice_equal(a->root, b->root) && slice_equal(a->manifest, b->manifest);
}
int sources_package_compare(const struct sources_package *a, const struct sources_package *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->version, b->version);
    if (!order) order = slice_compare(a->root, b->root);
    return order ? order : slice_compare(a->manifest, b->manifest);
}
struct members_part_list members_part_list_clone(struct members_part_list x) {
    struct members_part_list copy = COPY(x);
    return copy;
}
bool members_part_list_equal(struct members_part_list a, struct members_part_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(members_part_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int members_part_list_compare(struct members_part_list a, struct members_part_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = members_part_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sources_unit sources_unit_clone(const struct sources_unit *x) {
    struct sources_unit copy = *x;
    copy.file = ast_file_clone(&copy.file);
    copy.summary = SHARE(copy.summary);
    copy.targets = size_list_clone(copy.targets);
    copy.parts = members_part_list_clone(copy.parts);
    return copy;
}
bool sources_unit_equal(const struct sources_unit *a, const struct sources_unit *b) {
    return ast_file_equal(&a->file, &b->file) && (a->summary == b->summary || (a->summary && b->summary && file_ref_summary_equal(a->summary, b->summary))) && size_list_equal(a->targets, b->targets) && members_part_list_equal(a->parts, b->parts);
}
int sources_unit_compare(const struct sources_unit *a, const struct sources_unit *b) {
    int order = ast_file_compare(&a->file, &b->file);
    if (!order) order = (!a->summary || !b->summary ? !!a->summary - !!b->summary : file_ref_summary_compare(a->summary, b->summary));
    if (!order) order = size_list_compare(a->targets, b->targets);
    return order ? order : members_part_list_compare(a->parts, b->parts);
}
struct sources_unit_list sources_unit_list_clone(struct sources_unit_list x) {
    struct sources_unit_list copy = COPY(x);
    EACH (item, copy) *item = sources_unit_clone(item);
    return copy;
}
bool sources_unit_list_equal(struct sources_unit_list a, struct sources_unit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sources_unit_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sources_unit_list_compare(struct sources_unit_list a, struct sources_unit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sources_unit_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct use_fix_list use_fix_list_clone(struct use_fix_list x) {
    struct use_fix_list copy = COPY(x);
    EACH (item, copy) *item = use_fix_clone(item);
    return copy;
}
bool use_fix_list_equal(struct use_fix_list a, struct use_fix_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(use_fix_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int use_fix_list_compare(struct use_fix_list a, struct use_fix_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = use_fix_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct refused_refused refused_refused_clone(const struct refused_refused *x) {
    struct refused_refused copy = *x;
    copy.errors = compile_error_list_clone(copy.errors);
    copy.data_words = compile_error_list_clone(copy.data_words);
    copy.hidden = u32_hidden_pair_list_clone(copy.hidden);
    return copy;
}
bool refused_refused_equal(const struct refused_refused *a, const struct refused_refused *b) {
    return compile_error_list_equal(a->errors, b->errors) && compile_error_list_equal(a->data_words, b->data_words) && u32_hidden_pair_list_equal(a->hidden, b->hidden) && a->whole == b->whole;
}
int refused_refused_compare(const struct refused_refused *a, const struct refused_refused *b) {
    int order = compile_error_list_compare(a->errors, b->errors);
    if (!order) order = compile_error_list_compare(a->data_words, b->data_words);
    if (!order) order = u32_hidden_pair_list_compare(a->hidden, b->hidden);
    return order ? order : (a->whole > b->whole) - (a->whole < b->whole);
}
struct size_package_requirements_option_map size_package_requirements_option_map_clone(struct size_package_requirements_option_map x) {
    struct size_package_requirements_option_map copy = COPY(x);
    EACH (item, copy) {
        item->value = package_requirements_option_clone(item->value);
    }
    return copy;
}
bool size_package_requirements_option_map_equal(struct size_package_requirements_option_map a, struct size_package_requirements_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && package_requirements_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_package_requirements_option_map_compare(struct size_package_requirements_option_map a, struct size_package_requirements_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = package_requirements_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_package_step_pair_map size_size_package_step_pair_map_clone(struct size_size_package_step_pair_map x) {
    struct size_size_package_step_pair_map copy = COPY(x);
    return copy;
}
bool size_size_package_step_pair_map_equal(struct size_size_package_step_pair_map a, struct size_size_package_step_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && size_package_step_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_size_package_step_pair_map_compare(struct size_size_package_step_pair_map a, struct size_size_package_step_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = size_package_step_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct loader loader_clone(const struct loader *x) {
    struct loader copy = *x;
    copy.file_load = file_load_clone(&copy.file_load);
    copy.sources = sources_sources_clone(&copy.sources);
    copy.active = slice_list_clone(copy.active);
    copy.units = sources_unit_list_clone(copy.units);
    copy.cache = slice_size_map_clone(copy.cache);
    copy.fixes = use_fix_list_clone(copy.fixes);
    copy.proposed = size_size_pair_list_clone(copy.proposed);
    copy.declared = scope_kind_slice_pair_list_list_clone(copy.declared);
    copy.motion = slice_slice_pair_list_clone(copy.motion);
    copy.vars = var_tokens_tokens_option_clone(copy.vars);
    copy.refused = refused_refused_clone(&copy.refused);
    copy.edge_errors = compile_error_list_clone(copy.edge_errors);
    copy.declaration_diagnostics = preflight_diagnostic_list_clone(copy.declaration_diagnostics);
    copy.declaration_files = declaration_files_clone(&copy.declaration_files);
    copy.package_metadata = size_package_requirements_option_map_clone(copy.package_metadata);
    copy.imports = scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option_clone(copy.imports);
    copy.package_paths = size_size_package_step_pair_map_clone(copy.package_paths);
    return copy;
}
bool loader_equal(const struct loader *a, const struct loader *b) {
    return (a->cx == b->cx || (a->cx && b->cx && compile_cx_equal(a->cx, b->cx))) && file_load_equal(&a->file_load, &b->file_load) && slice_equal(a->app_root, b->app_root) && slice_equal(a->manifest_root, b->manifest_root) && slice_equal(a->root_given, b->root_given) && sources_sources_equal(&a->sources, &b->sources) && slice_list_equal(a->active, b->active) && sources_unit_list_equal(a->units, b->units) && slice_size_map_equal(a->cache, b->cache) && use_fix_list_equal(a->fixes, b->fixes) && size_size_pair_list_equal(a->proposed, b->proposed) && scope_kind_slice_pair_list_list_equal(a->declared, b->declared) && slice_slice_pair_list_equal(a->motion, b->motion) && var_tokens_tokens_option_equal(a->vars, b->vars) && refused_refused_equal(&a->refused, &b->refused) && a->keep_going == b->keep_going && compile_error_list_equal(a->edge_errors, b->edge_errors) && preflight_diagnostic_list_equal(a->declaration_diagnostics, b->declaration_diagnostics) && declaration_files_equal(&a->declaration_files, &b->declaration_files) && a->leaves_out_calls == b->leaves_out_calls && size_package_requirements_option_map_equal(a->package_metadata, b->package_metadata) && scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option_equal(a->imports, b->imports) && size_size_package_step_pair_map_equal(a->package_paths, b->package_paths);
}
int loader_compare(const struct loader *a, const struct loader *b) {
    int order = (!a->cx || !b->cx ? !!a->cx - !!b->cx : compile_cx_compare(a->cx, b->cx));
    if (!order) order = file_load_compare(&a->file_load, &b->file_load);
    if (!order) order = slice_compare(a->app_root, b->app_root);
    if (!order) order = slice_compare(a->manifest_root, b->manifest_root);
    if (!order) order = slice_compare(a->root_given, b->root_given);
    if (!order) order = sources_sources_compare(&a->sources, &b->sources);
    if (!order) order = slice_list_compare(a->active, b->active);
    if (!order) order = sources_unit_list_compare(a->units, b->units);
    if (!order) order = slice_size_map_compare(a->cache, b->cache);
    if (!order) order = use_fix_list_compare(a->fixes, b->fixes);
    if (!order) order = size_size_pair_list_compare(a->proposed, b->proposed);
    if (!order) order = scope_kind_slice_pair_list_list_compare(a->declared, b->declared);
    if (!order) order = slice_slice_pair_list_compare(a->motion, b->motion);
    if (!order) order = var_tokens_tokens_option_compare(a->vars, b->vars);
    if (!order) order = refused_refused_compare(&a->refused, &b->refused);
    if (!order) order = (a->keep_going > b->keep_going) - (a->keep_going < b->keep_going);
    if (!order) order = compile_error_list_compare(a->edge_errors, b->edge_errors);
    if (!order) order = preflight_diagnostic_list_compare(a->declaration_diagnostics, b->declaration_diagnostics);
    if (!order) order = declaration_files_compare(&a->declaration_files, &b->declaration_files);
    if (!order) order = (a->leaves_out_calls > b->leaves_out_calls) - (a->leaves_out_calls < b->leaves_out_calls);
    if (!order) order = size_package_requirements_option_map_compare(a->package_metadata, b->package_metadata);
    if (!order) order = scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option_compare(a->imports, b->imports);
    return order ? order : size_size_package_step_pair_map_compare(a->package_paths, b->package_paths);
}
struct walked walked_clone(const struct walked *x) {
    struct walked copy = *x;
    copy.local = slice_slice_pair_list_clone(copy.local);
    return copy;
}
bool walked_equal(const struct walked *a, const struct walked *b) {
    return slice_equal(a->file, b->file) && slice_equal(a->text, b->text) && a->direct == b->direct && slice_slice_pair_list_equal(a->local, b->local);
}
int walked_compare(const struct walked *a, const struct walked *b) {
    int order = slice_compare(a->file, b->file);
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = 0;
    return order ? order : slice_slice_pair_list_compare(a->local, b->local);
}
struct exports exports_clone(const struct exports *x) {
    struct exports copy = *x;
    copy.names = slice_set_clone(copy.names);
    copy.files = slice_list_clone(copy.files);
    copy.packages = slice_slice_pair_list_clone(copy.packages);
    return copy;
}
bool exports_equal(const struct exports *a, const struct exports *b) {
    return slice_set_equal(a->names, b->names) && slice_list_equal(a->files, b->files) && slice_slice_pair_list_equal(a->packages, b->packages);
}
int exports_compare(const struct exports *a, const struct exports *b) {
    int order = slice_set_compare(a->names, b->names);
    if (!order) order = slice_list_compare(a->files, b->files);
    return order ? order : slice_slice_pair_list_compare(a->packages, b->packages);
}
struct imported_names imported_names_clone(const struct imported_names *x) {
    struct imported_names copy = *x;
    copy.names = slice_set_clone(copy.names);
    copy.types = slice_set_clone(copy.types);
    copy.members = slice_set_clone(copy.members);
    return copy;
}
bool imported_names_equal(const struct imported_names *a, const struct imported_names *b) {
    return a->all == b->all
        && slice_set_equal(a->names, b->names)
        && slice_set_equal(a->types, b->types)
        && slice_set_equal(a->members, b->members)
#if CONTRACT_TS_IMPORTS
        && a->star == b->star
#endif
        ;
}
int imported_names_compare(const struct imported_names *a, const struct imported_names *b) {
    int order = 0;
    if (!order) order = (a->all > b->all) - (a->all < b->all);
    if (!order) order = slice_set_compare(a->names, b->names);
    if (!order) order = slice_set_compare(a->types, b->types);
    if (!order) order = slice_set_compare(a->members, b->members);
#if CONTRACT_TS_IMPORTS
    if (!order) order = (a->star > b->star) - (a->star < b->star);
#endif
    return order;
}
struct entry_source entry_source_clone(const struct entry_source *x) {
    return *x;
}
bool entry_source_equal(const struct entry_source *a, const struct entry_source *b) {
    return slice_equal(a->key, b->key) && slice_equal(a->text, b->text);
}
int entry_source_compare(const struct entry_source *a, const struct entry_source *b) {
    int order = slice_compare(a->key, b->key);
    return order ? order : slice_compare(a->text, b->text);
}
struct validated_entry validated_entry_clone(const struct validated_entry *x) {
    return *x;
}
bool validated_entry_equal(const struct validated_entry *a, const struct validated_entry *b) {
    return directory_equal(&a->directory, &b->directory) && slice_equal(a->root, b->root) && slice_equal(a->path, b->path) && slice_equal(a->key, b->key);
}
int validated_entry_compare(const struct validated_entry *a, const struct validated_entry *b) {
    int order = directory_compare(&a->directory, &b->directory);
    if (!order) order = slice_compare(a->root, b->root);
    if (!order) order = slice_compare(a->path, b->path);
    return order ? order : slice_compare(a->key, b->key);
}
struct library_library library_library_clone(const struct library_library *x) {
    struct library_library copy = *x;
    copy.components = slice_list_clone(copy.components);
    copy.read = slice_list_clone(copy.read);
    copy.packages = slice_list_clone(copy.packages);
    return copy;
}
bool library_library_equal(const struct library_library *a, const struct library_library *b) {
    return slice_list_equal(a->components, b->components) && slice_list_equal(a->read, b->read) && slice_list_equal(a->packages, b->packages);
}
int library_library_compare(const struct library_library *a, const struct library_library *b) {
    int order = slice_list_compare(a->components, b->components);
    if (!order) order = slice_list_compare(a->read, b->read);
    return order ? order : slice_list_compare(a->packages, b->packages);
}
struct library_package library_package_clone(const struct library_package *x) {
    struct library_package copy = *x;
    copy.roots = slice_list_clone(copy.roots);
    return copy;
}
bool library_package_equal(const struct library_package *a, const struct library_package *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->root, b->root) && slice_list_equal(a->roots, b->roots) && (a->manifest == b->manifest || (a->manifest && b->manifest && json_equal((*a->manifest), (*b->manifest))));
}
int library_package_compare(const struct library_package *a, const struct library_package *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->root, b->root);
    if (!order) order = slice_list_compare(a->roots, b->roots);
    return order ? order : (!a->manifest || !b->manifest ? !!a->manifest - !!b->manifest : json_compare((*a->manifest), (*b->manifest)));
}
struct members_part members_part_clone(struct members_part x) {
    return x;
}
bool members_part_equal(struct members_part a, struct members_part b) {
    return a.component == b.component && a.line == b.line && a.unit == b.unit;
}
int members_part_compare(struct members_part a, struct members_part b) {
    int order = (a.component > b.component) - (a.component < b.component);
    if (!order) order = (a.line > b.line) - (a.line < b.line);
    return order ? order : (a.unit > b.unit) - (a.unit < b.unit);
}
struct resolve_resolved_option resolve_resolved_option_clone(struct resolve_resolved_option x) {
    return x;
}
bool resolve_resolved_option_equal(struct resolve_resolved_option a, struct resolve_resolved_option b) {
    return a.some == b.some && (!a.some || resolve_resolved_equal(&a.value, &b.value));
}
int resolve_resolved_option_compare(struct resolve_resolved_option a, struct resolve_resolved_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return resolve_resolved_compare(&a.value, &b.value);
}
struct platform_selected platform_selected_clone(const struct platform_selected *x) {
    return *x;
}
bool platform_selected_equal(const struct platform_selected *a, const struct platform_selected *b) {
    return resolve_resolved_equal(&a->resolved, &b->resolved) && slice_equal(a->specifier, b->specifier) && resolve_resolved_option_equal(a->interface, b->interface);
}
int platform_selected_compare(const struct platform_selected *a, const struct platform_selected *b) {
    int order = resolve_resolved_compare(&a->resolved, &b->resolved);
    if (!order) order = slice_compare(a->specifier, b->specifier);
    return order ? order : resolve_resolved_option_compare(a->interface, b->interface);
}
struct driver_sources_platform_entry driver_sources_platform_entry_clone(const struct driver_sources_platform_entry *x) {
    struct driver_sources_platform_entry copy = *x;
    copy.roots = bool_slice_list_pair_clone(&copy.roots);
    return copy;
}
bool driver_sources_platform_entry_equal(const struct driver_sources_platform_entry *a, const struct driver_sources_platform_entry *b) {
    return slice_equal(a->root, b->root) && slice_equal(a->path, b->path) && slice_equal(a->key, b->key) && slice_equal(a->src, b->src) && bool_slice_list_pair_equal(&a->roots, &b->roots) && slice_option_equal(a->data_module, b->data_module);
}
int driver_sources_platform_entry_compare(const struct driver_sources_platform_entry *a, const struct driver_sources_platform_entry *b) {
    int order = slice_compare(a->root, b->root);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = slice_compare(a->key, b->key);
    if (!order) order = slice_compare(a->src, b->src);
    if (!order) order = bool_slice_list_pair_compare(&a->roots, &b->roots);
    return order ? order : slice_option_compare(a->data_module, b->data_module);
}
struct entry_calls entry_calls_clone(const struct entry_calls *x) {
    struct entry_calls copy = *x;
    copy.written = slice_syntax_span_map_clone(copy.written);
    copy.run = slice_syntax_span_map_option_clone(copy.run);
    return copy;
}
bool entry_calls_equal(const struct entry_calls *a, const struct entry_calls *b) {
    return slice_syntax_span_map_equal(a->written, b->written) && slice_syntax_span_map_option_equal(a->run, b->run);
}
int entry_calls_compare(const struct entry_calls *a, const struct entry_calls *b) {
    int order = slice_syntax_span_map_compare(a->written, b->written);
    return order ? order : slice_syntax_span_map_option_compare(a->run, b->run);
}
struct sources_source_list sources_source_list_clone(struct sources_source_list x) {
    struct sources_source_list copy = COPY(x);
    return copy;
}
bool sources_source_list_equal(struct sources_source_list a, struct sources_source_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sources_source_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sources_source_list_compare(struct sources_source_list a, struct sources_source_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sources_source_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct graph_base graph_base_clone(const struct graph_base *x) {
    struct graph_base copy = *x;
    copy.sources = sources_sources_clone(&copy.sources);
    copy.base = sources_source_list_clone(copy.base);
    copy.images = svg_images_clone(&copy.images);
    copy.params = param_token_list_clone(copy.params);
    copy.loaded_identities = slice_list_clone(copy.loaded_identities);
    copy.identities = slice_list_clone(copy.identities);
    copy.errors = compile_error_list_clone(copy.errors);
    return copy;
}
bool graph_base_equal(const struct graph_base *a, const struct graph_base *b) {
    return slice_equal(a->root_key, b->root_key) && sources_sources_equal(&a->sources, &b->sources) && sources_source_list_equal(a->base, b->base) && svg_images_equal(&a->images, &b->images) && param_token_list_equal(a->params, b->params) && slice_list_equal(a->loaded_identities, b->loaded_identities) && slice_list_equal(a->identities, b->identities) && compile_error_list_equal(a->errors, b->errors) && slice_equal(a->app_root, b->app_root);
}
int graph_base_compare(const struct graph_base *a, const struct graph_base *b) {
    int order = slice_compare(a->root_key, b->root_key);
    if (!order) order = sources_sources_compare(&a->sources, &b->sources);
    if (!order) order = sources_source_list_compare(a->base, b->base);
    if (!order) order = svg_images_compare(&a->images, &b->images);
    if (!order) order = param_token_list_compare(a->params, b->params);
    if (!order) order = slice_list_compare(a->loaded_identities, b->loaded_identities);
    if (!order) order = slice_list_compare(a->identities, b->identities);
    if (!order) order = compile_error_list_compare(a->errors, b->errors);
    return order ? order : slice_compare(a->app_root, b->app_root);
}
struct use_line use_line_clone(const struct use_line *x) {
    return *x;
}
bool use_line_equal(const struct use_line *a, const struct use_line *b) {
    return u32_option_equal(a->line, b->line) && slice_equal(a->text, b->text);
}
int use_line_compare(const struct use_line *a, const struct use_line *b) {
    int order = u32_option_compare(a->line, b->line);
    return order ? order : slice_compare(a->text, b->text);
}
struct use_line_list use_line_list_clone(struct use_line_list x) {
    struct use_line_list copy = COPY(x);
    return copy;
}
bool use_line_list_equal(struct use_line_list a, struct use_line_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(use_line_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int use_line_list_compare(struct use_line_list a, struct use_line_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = use_line_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct use_fix use_fix_clone(const struct use_fix *x) {
    struct use_fix copy = *x;
    copy.lines = use_line_list_clone(copy.lines);
    copy.unresolved = slice_list_clone(copy.unresolved);
    copy.brings = size_list_clone(copy.brings);
    copy.error = compile_error_clone(&copy.error);
    return copy;
}
bool use_fix_equal(const struct use_fix *a, const struct use_fix *b) {
    return a->unit == b->unit && slice_equal(a->path, b->path) && use_line_list_equal(a->lines, b->lines) && slice_list_equal(a->unresolved, b->unresolved) && size_list_equal(a->brings, b->brings) && compile_error_equal(&a->error, &b->error);
}
int use_fix_compare(const struct use_fix *a, const struct use_fix *b) {
    int order = (a->unit > b->unit) - (a->unit < b->unit);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = use_line_list_compare(a->lines, b->lines);
    if (!order) order = slice_list_compare(a->unresolved, b->unresolved);
    if (!order) order = size_list_compare(a->brings, b->brings);
    return order ? order : compile_error_compare(&a->error, &b->error);
}
struct element_attr_list element_attr_list_clone(struct element_attr_list x) {
    struct element_attr_list copy = COPY(x);
    return copy;
}
bool element_attr_list_equal(struct element_attr_list a, struct element_attr_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(element_attr_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int element_attr_list_compare(struct element_attr_list a, struct element_attr_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = element_attr_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct elements_element elements_element_clone(const struct elements_element *x) {
    struct elements_element copy = *x;
    copy.attrs = element_attr_list_clone(copy.attrs);
    return copy;
}
bool elements_element_equal(const struct elements_element *a, const struct elements_element *b) {
    return slice_equal(a->tag, b->tag) && syntax_span_equal(a->span, b->span) && slice_option_equal(a->component, b->component) && element_attr_list_equal(a->attrs, b->attrs);
}
int elements_element_compare(const struct elements_element *a, const struct elements_element *b) {
    int order = slice_compare(a->tag, b->tag);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = slice_option_compare(a->component, b->component);
    return order ? order : element_attr_list_compare(a->attrs, b->attrs);
}
struct element_attr element_attr_clone(const struct element_attr *x) {
    return *x;
}
bool element_attr_equal(const struct element_attr *a, const struct element_attr *b) {
    return slice_equal(a->name, b->name) && syntax_span_equal(a->span, b->span) && slice_syntax_span_pair_option_equal(a->string, b->string);
}
int element_attr_compare(const struct element_attr *a, const struct element_attr *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = syntax_span_compare(a->span, b->span);
    return order ? order : slice_syntax_span_pair_option_compare(a->string, b->string);
}
struct driver_types_checked driver_types_checked_clone(const struct driver_types_checked *x) {
    struct driver_types_checked copy = *x;
    copy.aliases = slice_slice_map_clone(copy.aliases);
    return copy;
}
bool driver_types_checked_equal(const struct driver_types_checked *a, const struct driver_types_checked *b) {
    return (a->shapes == b->shapes || (a->shapes && b->shapes && types_shapes_equal(a->shapes, b->shapes))) && slice_slice_map_equal(a->aliases, b->aliases);
}
int driver_types_checked_compare(const struct driver_types_checked *a, const struct driver_types_checked *b) {
    int order = (!a->shapes || !b->shapes ? !!a->shapes - !!b->shapes : types_shapes_compare(a->shapes, b->shapes));
    return order ? order : slice_slice_map_compare(a->aliases, b->aliases);
}
struct driver_terminal_scope driver_terminal_scope_clone(const struct driver_terminal_scope *x) {
    struct driver_terminal_scope copy = *x;
    copy.styles = slice_ast_attr_list_map_clone(copy.styles);
    copy.tokens = slice_forma_measure_value_list_map_clone(copy.tokens);
    return copy;
}
bool driver_terminal_scope_equal(const struct driver_terminal_scope *a, const struct driver_terminal_scope *b) {
    return slice_ast_attr_list_map_equal(a->styles, b->styles) && slice_forma_measure_value_list_map_equal(a->tokens, b->tokens);
}
int driver_terminal_scope_compare(const struct driver_terminal_scope *a, const struct driver_terminal_scope *b) {
    int order = slice_ast_attr_list_map_compare(a->styles, b->styles);
    return order ? order : slice_forma_measure_value_list_map_compare(a->tokens, b->tokens);
}
struct warnings_finding_compile_error_list warnings_finding_compile_error_list_clone(struct warnings_finding_compile_error_list x) {
    struct warnings_finding_compile_error_list copy = COPY(x);
    EACH (item, copy) *item = warnings_finding_compile_error_clone(item);
    return copy;
}
bool warnings_finding_compile_error_list_equal(struct warnings_finding_compile_error_list a, struct warnings_finding_compile_error_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(warnings_finding_compile_error_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int warnings_finding_compile_error_list_compare(struct warnings_finding_compile_error_list a, struct warnings_finding_compile_error_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = warnings_finding_compile_error_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct termination termination_clone(const struct termination *x) {
    struct termination copy = *x;
    copy.warnings = warnings_finding_compile_error_list_clone(copy.warnings);
    return copy;
}
bool termination_equal(const struct termination *a, const struct termination *b) {
    return coverage_equal(&a->coverage, &b->coverage) && a->list_sites == b->list_sites && a->list_loops == b->list_loops && a->render_loops == b->render_loops && a->max_list_steps == b->max_list_steps && a->max_render_rows == b->max_render_rows && a->declared_maxima == b->declared_maxima && a->outlet_visits == b->outlet_visits && warnings_finding_compile_error_list_equal(a->warnings, b->warnings);
}
int termination_compare(const struct termination *a, const struct termination *b) {
    int order = coverage_compare(&a->coverage, &b->coverage);
    if (!order) order = (a->list_sites > b->list_sites) - (a->list_sites < b->list_sites);
    if (!order) order = (a->list_loops > b->list_loops) - (a->list_loops < b->list_loops);
    if (!order) order = (a->render_loops > b->render_loops) - (a->render_loops < b->render_loops);
    if (!order) order = (a->max_list_steps > b->max_list_steps) - (a->max_list_steps < b->max_list_steps);
    if (!order) order = (a->max_render_rows > b->max_render_rows) - (a->max_render_rows < b->max_render_rows);
    if (!order) order = (a->declared_maxima > b->declared_maxima) - (a->declared_maxima < b->declared_maxima);
    if (!order) order = (a->outlet_visits > b->outlet_visits) - (a->outlet_visits < b->outlet_visits);
    return order ? order : warnings_finding_compile_error_list_compare(a->warnings, b->warnings);
}
struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map_clone(struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map x) {
    struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map copy = COPY(x);
    return copy;
}
bool bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map_equal(struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map a, struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bool_bool_pair_slice_u32_u32_slice_tuple_equal(&a.at[i].key, &b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && compile_error_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map_compare(struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map a, struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bool_bool_pair_slice_u32_u32_slice_tuple_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : compile_error_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct termination_open termination_open_clone(const struct termination_open *x) {
    struct termination_open copy = *x;
    copy.places = bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map_clone(copy.places);
    copy.advice = slice_list_clone(copy.advice);
    copy.also = slice_list_clone(copy.also);
    return copy;
}
bool termination_open_equal(const struct termination_open *a, const struct termination_open *b) {
    return a->editable == b->editable && bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map_equal(a->places, b->places) && slice_list_equal(a->advice, b->advice) && warnings_stop_ref_slice_pair_option_equal(a->stop, b->stop) && slice_list_equal(a->also, b->also);
}
int termination_open_compare(const struct termination_open *a, const struct termination_open *b) {
    int order = (a->editable > b->editable) - (a->editable < b->editable);
    if (!order) order = bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map_compare(a->places, b->places);
    if (!order) order = slice_list_compare(a->advice, b->advice);
    if (!order) order = warnings_stop_ref_slice_pair_option_compare(a->stop, b->stop);
    return order ? order : slice_list_compare(a->also, b->also);
}
struct pure_assert_scope pure_assert_scope_clone(const struct pure_assert_scope *x) {
    struct pure_assert_scope copy = *x;
    copy.derive_cache = u32_plan_value_map_clone(copy.derive_cache);
    return copy;
}
bool pure_assert_scope_equal(const struct pure_assert_scope *a, const struct pure_assert_scope *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && u32_plan_value_map_equal(a->derive_cache, b->derive_cache) && size_option_equal(a->delay_depth, b->delay_depth);
}
int pure_assert_scope_compare(const struct pure_assert_scope *a, const struct pure_assert_scope *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = u32_plan_value_map_compare(a->derive_cache, b->derive_cache);
    return order ? order : size_option_compare(a->delay_depth, b->delay_depth);
}
struct static_data_read_error static_data_read_error_clone(const struct static_data_read_error *x) {
    return *x;
}
bool static_data_read_error_equal(const struct static_data_read_error *a, const struct static_data_read_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STATIC_DATA_READ_ERROR_TOO_LARGE:
        return a->too_large.limit == b->too_large.limit;
    case STATIC_DATA_READ_ERROR_IO:
        return slice_equal(a->io, b->io);
    default:
        return true;
    }
}
int static_data_read_error_compare(const struct static_data_read_error *a, const struct static_data_read_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STATIC_DATA_READ_ERROR_TOO_LARGE: {
        return (a->too_large.limit > b->too_large.limit) - (a->too_large.limit < b->too_large.limit);
    }
    case STATIC_DATA_READ_ERROR_IO: {
        return slice_compare(a->io, b->io);
    }
    default:
        return 0;
    }
}
struct warnings_finding_compile_error warnings_finding_compile_error_clone(const struct warnings_finding_compile_error *x) {
    struct warnings_finding_compile_error copy = *x;
    copy.error = compile_error_clone(&copy.error);
    copy.causes = warnings_cause_list_clone(copy.causes);
    return copy;
}
bool warnings_finding_compile_error_equal(const struct warnings_finding_compile_error *a, const struct warnings_finding_compile_error *b) {
    return compile_error_equal(&a->error, &b->error) && slice_equal(a->site, b->site) && warnings_cause_list_equal(a->causes, b->causes) && warnings_stop_option_equal(a->stop, b->stop);
}
int warnings_finding_compile_error_compare(const struct warnings_finding_compile_error *a, const struct warnings_finding_compile_error *b) {
    int order = compile_error_compare(&a->error, &b->error);
    if (!order) order = slice_compare(a->site, b->site);
    if (!order) order = warnings_cause_list_compare(a->causes, b->causes);
    return order ? order : warnings_stop_option_compare(a->stop, b->stop);
}
struct lowered_plan_sites_option_pair_compile_error_list_result lowered_plan_sites_option_pair_compile_error_list_result_clone(const struct lowered_plan_sites_option_pair_compile_error_list_result *x) {
    struct lowered_plan_sites_option_pair_compile_error_list_result copy = *x;
    if (copy.ok) copy.value = lowered_plan_sites_option_pair_clone(&copy.value);
    if (!copy.ok) copy.error = compile_error_list_clone(copy.error);
    return copy;
}
bool lowered_plan_sites_option_pair_compile_error_list_result_equal(const struct lowered_plan_sites_option_pair_compile_error_list_result *a, const struct lowered_plan_sites_option_pair_compile_error_list_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? lowered_plan_sites_option_pair_equal(&a->value, &b->value) : compile_error_list_equal(a->error, b->error);
}
int lowered_plan_sites_option_pair_compile_error_list_result_compare(const struct lowered_plan_sites_option_pair_compile_error_list_result *a, const struct lowered_plan_sites_option_pair_compile_error_list_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? lowered_plan_sites_option_pair_compare(&a->value, &b->value) : compile_error_list_compare(a->error, b->error);
}
struct component_locations_option component_locations_option_clone(struct component_locations_option x) {
    struct component_locations_option copy = x;
    if (copy.some) copy.value = component_locations_clone(&copy.value);
    return copy;
}
bool component_locations_option_equal(struct component_locations_option a, struct component_locations_option b) {
    return a.some == b.some && (!a.some || component_locations_equal(&a.value, &b.value));
}
int component_locations_option_compare(struct component_locations_option a, struct component_locations_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return component_locations_compare(&a.value, &b.value);
}
struct plan_source_map_pair plan_source_map_pair_clone(const struct plan_source_map_pair *x) {
    struct plan_source_map_pair copy = *x;
    copy.first = plan_clone(&copy.first);
    copy.second = source_map_clone(&copy.second);
    return copy;
}
bool plan_source_map_pair_equal(const struct plan_source_map_pair *a, const struct plan_source_map_pair *b) {
    return plan_equal(&a->first, &b->first) && source_map_equal(&a->second, &b->second);
}
int plan_source_map_pair_compare(const struct plan_source_map_pair *a, const struct plan_source_map_pair *b) {
    int order = plan_compare(&a->first, &b->first);
    return order ? order : source_map_compare(&a->second, &b->second);
}
struct ast_file_sources_sources_pair ast_file_sources_sources_pair_clone(const struct ast_file_sources_sources_pair *x) {
    struct ast_file_sources_sources_pair copy = *x;
    copy.first = ast_file_clone(&copy.first);
    copy.second = sources_sources_clone(&copy.second);
    return copy;
}
bool ast_file_sources_sources_pair_equal(const struct ast_file_sources_sources_pair *a, const struct ast_file_sources_sources_pair *b) {
    return ast_file_equal(&a->first, &b->first) && sources_sources_equal(&a->second, &b->second);
}
int ast_file_sources_sources_pair_compare(const struct ast_file_sources_sources_pair *a, const struct ast_file_sources_sources_pair *b) {
    int order = ast_file_compare(&a->first, &b->first);
    return order ? order : sources_sources_compare(&a->second, &b->second);
}
struct ast_file_sources_sources_pair_compile_error_list_result ast_file_sources_sources_pair_compile_error_list_result_clone(const struct ast_file_sources_sources_pair_compile_error_list_result *x) {
    struct ast_file_sources_sources_pair_compile_error_list_result copy = *x;
    if (copy.ok) copy.value = ast_file_sources_sources_pair_clone(&copy.value);
    if (!copy.ok) copy.error = compile_error_list_clone(copy.error);
    return copy;
}
bool ast_file_sources_sources_pair_compile_error_list_result_equal(const struct ast_file_sources_sources_pair_compile_error_list_result *a, const struct ast_file_sources_sources_pair_compile_error_list_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? ast_file_sources_sources_pair_equal(&a->value, &b->value) : compile_error_list_equal(a->error, b->error);
}
int ast_file_sources_sources_pair_compile_error_list_result_compare(const struct ast_file_sources_sources_pair_compile_error_list_result *a, const struct ast_file_sources_sources_pair_compile_error_list_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? ast_file_sources_sources_pair_compare(&a->value, &b->value) : compile_error_list_compare(a->error, b->error);
}
struct slice_event_stream_pair slice_event_stream_pair_clone(const struct slice_event_stream_pair *x) {
    return *x;
}
bool slice_event_stream_pair_equal(const struct slice_event_stream_pair *a, const struct slice_event_stream_pair *b) {
    return slice_equal(a->first, b->first) && event_stream_equal(&a->second, &b->second);
}
int slice_event_stream_pair_compare(const struct slice_event_stream_pair *a, const struct slice_event_stream_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : event_stream_compare(&a->second, &b->second);
}
struct map_declaration_slice_pair map_declaration_slice_pair_clone(struct map_declaration_slice_pair x) {
    return x;
}
bool map_declaration_slice_pair_equal(struct map_declaration_slice_pair a, struct map_declaration_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int map_declaration_slice_pair_compare(struct map_declaration_slice_pair a, struct map_declaration_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct slice_u8_x32_pair_driver_cache_entry_slice_pair slice_u8_x32_pair_driver_cache_entry_slice_pair_clone(const struct slice_u8_x32_pair_driver_cache_entry_slice_pair *x) {
    return *x;
}
bool slice_u8_x32_pair_driver_cache_entry_slice_pair_equal(const struct slice_u8_x32_pair_driver_cache_entry_slice_pair *a, const struct slice_u8_x32_pair_driver_cache_entry_slice_pair *b) {
    return slice_u8_x32_pair_equal(&a->first, &b->first) && driver_cache_entry_slice_equal(&a->second, &b->second);
}
int slice_u8_x32_pair_driver_cache_entry_slice_pair_compare(const struct slice_u8_x32_pair_driver_cache_entry_slice_pair *a, const struct slice_u8_x32_pair_driver_cache_entry_slice_pair *b) {
    int order = slice_u8_x32_pair_compare(&a->first, &b->first);
    return order ? order : driver_cache_entry_slice_compare(&a->second, &b->second);
}
struct slice_u8_x32_pair_driver_cache_entry_slice_pair_option slice_u8_x32_pair_driver_cache_entry_slice_pair_option_clone(struct slice_u8_x32_pair_driver_cache_entry_slice_pair_option x) {
    return x;
}
bool slice_u8_x32_pair_driver_cache_entry_slice_pair_option_equal(struct slice_u8_x32_pair_driver_cache_entry_slice_pair_option a, struct slice_u8_x32_pair_driver_cache_entry_slice_pair_option b) {
    return a.some == b.some && (!a.some || slice_u8_x32_pair_driver_cache_entry_slice_pair_equal(&a.value, &b.value));
}
int slice_u8_x32_pair_driver_cache_entry_slice_pair_option_compare(struct slice_u8_x32_pair_driver_cache_entry_slice_pair_option a, struct slice_u8_x32_pair_driver_cache_entry_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_u8_x32_pair_driver_cache_entry_slice_pair_compare(&a.value, &b.value);
}
struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_clone(const struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair *x) {
    struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair copy = *x;
    copy.second = driver_cache_entry_cached_file_unit_clone(&copy.second);
    return copy;
}
bool slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_equal(const struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair *a, const struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair *b) {
    return slice_u8_x32_pair_equal(&a->first, &b->first) && driver_cache_entry_cached_file_unit_equal(&a->second, &b->second);
}
int slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_compare(const struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair *a, const struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair *b) {
    int order = slice_u8_x32_pair_compare(&a->first, &b->first);
    return order ? order : driver_cache_entry_cached_file_unit_compare(&a->second, &b->second);
}
struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option_clone(struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option x) {
    struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option copy = x;
    if (copy.some) copy.value = slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_clone(&copy.value);
    return copy;
}
bool slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option_equal(struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option a, struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option b) {
    return a.some == b.some && (!a.some || slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_equal(&a.value, &b.value));
}
int slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option_compare(struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option a, struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_compare(&a.value, &b.value);
}
struct diagnostic_fix_option diagnostic_fix_option_clone(struct diagnostic_fix_option x) {
    struct diagnostic_fix_option copy = x;
    if (copy.some) copy.value = diagnostic_fix_clone(&copy.value);
    return copy;
}
bool diagnostic_fix_option_equal(struct diagnostic_fix_option a, struct diagnostic_fix_option b) {
    return a.some == b.some && (!a.some || diagnostic_fix_equal(&a.value, &b.value));
}
int diagnostic_fix_option_compare(struct diagnostic_fix_option a, struct diagnostic_fix_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return diagnostic_fix_compare(&a.value, &b.value);
}
struct text_replacement_option text_replacement_option_clone(struct text_replacement_option x) {
    return x;
}
bool text_replacement_option_equal(struct text_replacement_option a, struct text_replacement_option b) {
    return a.some == b.some && (!a.some || text_replacement_equal(&a.value, &b.value));
}
int text_replacement_option_compare(struct text_replacement_option a, struct text_replacement_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return text_replacement_compare(&a.value, &b.value);
}
struct slice_legacy_setting_map slice_legacy_setting_map_clone(struct slice_legacy_setting_map x) {
    struct slice_legacy_setting_map copy = COPY(x);
    return copy;
}
bool slice_legacy_setting_map_equal(struct slice_legacy_setting_map a, struct slice_legacy_setting_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && legacy_setting_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_legacy_setting_map_compare(struct slice_legacy_setting_map a, struct slice_legacy_setting_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = legacy_setting_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct paren_list paren_list_clone(struct paren_list x) {
    struct paren_list copy = COPY(x);
    return copy;
}
bool paren_list_equal(struct paren_list a, struct paren_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(paren_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int paren_list_compare(struct paren_list a, struct paren_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = paren_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lit_list lit_list_clone(struct lit_list x) {
    struct lit_list copy = COPY(x);
    return copy;
}
bool lit_list_equal(struct lit_list a, struct lit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lit_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lit_list_compare(struct lit_list a, struct lit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lit_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lit_list_option lit_list_option_clone(struct lit_list_option x) {
    struct lit_list_option copy = x;
    if (copy.some) copy.value = lit_list_clone(copy.value);
    return copy;
}
bool lit_list_option_equal(struct lit_list_option a, struct lit_list_option b) {
    return a.some == b.some && (!a.some || lit_list_equal(a.value, b.value));
}
int lit_list_option_compare(struct lit_list_option a, struct lit_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lit_list_compare(a.value, b.value);
}
struct grants_device_list grants_device_list_clone(struct grants_device_list x) {
    struct grants_device_list copy = COPY(x);
    EACH (item, copy) *item = grants_device_clone(item);
    return copy;
}
bool grants_device_list_equal(struct grants_device_list a, struct grants_device_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(grants_device_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int grants_device_list_compare(struct grants_device_list a, struct grants_device_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = grants_device_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct source_map_option source_map_option_clone(struct source_map_option x) {
    struct source_map_option copy = x;
    if (copy.some) copy.value = source_map_clone(&copy.value);
    return copy;
}
bool source_map_option_equal(struct source_map_option a, struct source_map_option b) {
    return a.some == b.some && (!a.some || source_map_equal(&a.value, &b.value));
}
int source_map_option_compare(struct source_map_option a, struct source_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return source_map_compare(&a.value, &b.value);
}
struct lowered_plan_source_map_option_pair lowered_plan_source_map_option_pair_clone(const struct lowered_plan_source_map_option_pair *x) {
    struct lowered_plan_source_map_option_pair copy = *x;
    copy.first = lowered_plan_clone(&copy.first);
    copy.second = source_map_option_clone(copy.second);
    return copy;
}
bool lowered_plan_source_map_option_pair_equal(const struct lowered_plan_source_map_option_pair *a, const struct lowered_plan_source_map_option_pair *b) {
    return lowered_plan_equal(&a->first, &b->first) && source_map_option_equal(a->second, b->second);
}
int lowered_plan_source_map_option_pair_compare(const struct lowered_plan_source_map_option_pair *a, const struct lowered_plan_source_map_option_pair *b) {
    int order = lowered_plan_compare(&a->first, &b->first);
    return order ? order : source_map_option_compare(a->second, b->second);
}
struct unit_compile_error_list_result unit_compile_error_list_result_clone(const struct unit_compile_error_list_result *x) {
    struct unit_compile_error_list_result copy = *x;
    if (!copy.ok) copy.error = compile_error_list_clone(copy.error);
    return copy;
}
bool unit_compile_error_list_result_equal(const struct unit_compile_error_list_result *a, const struct unit_compile_error_list_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? true : compile_error_list_equal(a->error, b->error);
}
int unit_compile_error_list_result_compare(const struct unit_compile_error_list_result *a, const struct unit_compile_error_list_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? 0 : compile_error_list_compare(a->error, b->error);
}
struct unit_compile_error_list_result_checked_diagnostics_pair unit_compile_error_list_result_checked_diagnostics_pair_clone(const struct unit_compile_error_list_result_checked_diagnostics_pair *x) {
    struct unit_compile_error_list_result_checked_diagnostics_pair copy = *x;
    copy.first = unit_compile_error_list_result_clone(&copy.first);
    copy.second = checked_diagnostics_clone(&copy.second);
    return copy;
}
bool unit_compile_error_list_result_checked_diagnostics_pair_equal(const struct unit_compile_error_list_result_checked_diagnostics_pair *a, const struct unit_compile_error_list_result_checked_diagnostics_pair *b) {
    return unit_compile_error_list_result_equal(&a->first, &b->first) && checked_diagnostics_equal(&a->second, &b->second);
}
int unit_compile_error_list_result_checked_diagnostics_pair_compare(const struct unit_compile_error_list_result_checked_diagnostics_pair *a, const struct unit_compile_error_list_result_checked_diagnostics_pair *b) {
    int order = unit_compile_error_list_result_compare(&a->first, &b->first);
    return order ? order : checked_diagnostics_compare(&a->second, &b->second);
}
struct captured_manifest_option captured_manifest_option_clone(struct captured_manifest_option x) {
    struct captured_manifest_option copy = x;
    if (copy.some) copy.value = captured_manifest_clone(copy.value);
    return copy;
}
bool captured_manifest_option_equal(struct captured_manifest_option a, struct captured_manifest_option b) {
    return a.some == b.some && (!a.some || captured_manifest_equal(a.value, b.value));
}
int captured_manifest_option_compare(struct captured_manifest_option a, struct captured_manifest_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return captured_manifest_compare(a.value, b.value);
}
struct web_auth_option web_auth_option_clone(struct web_auth_option x) {
    struct web_auth_option copy = x;
    if (copy.some) copy.value = web_auth_clone(&copy.value);
    return copy;
}
bool web_auth_option_equal(struct web_auth_option a, struct web_auth_option b) {
    return a.some == b.some && (!a.some || web_auth_equal(&a.value, &b.value));
}
int web_auth_option_compare(struct web_auth_option a, struct web_auth_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return web_auth_compare(&a.value, &b.value);
}
struct schema_option schema_option_clone(struct schema_option x) {
    struct schema_option copy = x;
    if (copy.some) copy.value = schema_clone(&copy.value);
    return copy;
}
bool schema_option_equal(struct schema_option a, struct schema_option b) {
    return a.some == b.some && (!a.some || schema_equal(&a.value, &b.value));
}
int schema_option_compare(struct schema_option a, struct schema_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return schema_compare(&a.value, &b.value);
}
struct slice_package_entry_map slice_package_entry_map_clone(struct slice_package_entry_map x) {
    struct slice_package_entry_map copy = COPY(x);
    return copy;
}
bool slice_package_entry_map_equal(struct slice_package_entry_map a, struct slice_package_entry_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && package_entry_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_package_entry_map_compare(struct slice_package_entry_map a, struct slice_package_entry_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = package_entry_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct package_use_list package_use_list_clone(struct package_use_list x) {
    struct package_use_list copy = COPY(x);
    EACH (item, copy) *item = package_use_clone(item);
    return copy;
}
bool package_use_list_equal(struct package_use_list a, struct package_use_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(package_use_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int package_use_list_compare(struct package_use_list a, struct package_use_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = package_use_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct package_view_list package_view_list_clone(struct package_view_list x) {
    struct package_view_list copy = COPY(x);
    EACH (item, copy) *item = package_view_clone(item);
    return copy;
}
bool package_view_list_equal(struct package_view_list a, struct package_view_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(package_view_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int package_view_list_compare(struct package_view_list a, struct package_view_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = package_view_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_package_view_pair_list slice_package_view_pair_list_clone(struct slice_package_view_pair_list x) {
    struct slice_package_view_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_package_view_pair_clone(item);
    return copy;
}
bool slice_package_view_pair_list_equal(struct slice_package_view_pair_list a, struct slice_package_view_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_package_view_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_package_view_pair_list_compare(struct slice_package_view_pair_list a, struct slice_package_view_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_package_view_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_package_view_pair slice_package_view_pair_clone(const struct slice_package_view_pair *x) {
    struct slice_package_view_pair copy = *x;
    copy.second = package_view_clone(&copy.second);
    return copy;
}
bool slice_package_view_pair_equal(const struct slice_package_view_pair *a, const struct slice_package_view_pair *b) {
    return slice_equal(a->first, b->first) && package_view_equal(&a->second, &b->second);
}
int slice_package_view_pair_compare(const struct slice_package_view_pair *a, const struct slice_package_view_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : package_view_compare(&a->second, &b->second);
}
struct package_view_ref_slice_slice_pair_field_default_map_pair package_view_ref_slice_slice_pair_field_default_map_pair_clone(const struct package_view_ref_slice_slice_pair_field_default_map_pair *x) {
    struct package_view_ref_slice_slice_pair_field_default_map_pair copy = *x;
    copy.second = slice_slice_pair_field_default_map_clone(copy.second);
    return copy;
}
bool package_view_ref_slice_slice_pair_field_default_map_pair_equal(const struct package_view_ref_slice_slice_pair_field_default_map_pair *a, const struct package_view_ref_slice_slice_pair_field_default_map_pair *b) {
    return (a->first == b->first || (a->first && b->first && package_view_equal(a->first, b->first))) && slice_slice_pair_field_default_map_equal(a->second, b->second);
}
int package_view_ref_slice_slice_pair_field_default_map_pair_compare(const struct package_view_ref_slice_slice_pair_field_default_map_pair *a, const struct package_view_ref_slice_slice_pair_field_default_map_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : package_view_compare(a->first, b->first));
    return order ? order : slice_slice_pair_field_default_map_compare(a->second, b->second);
}
struct unreadable_option unreadable_option_clone(struct unreadable_option x) {
    return x;
}
bool unreadable_option_equal(struct unreadable_option a, struct unreadable_option b) {
    return a.some == b.some && (!a.some || unreadable_equal(&a.value, &b.value));
}
int unreadable_option_compare(struct unreadable_option a, struct unreadable_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return unreadable_compare(&a.value, &b.value);
}
struct package_design_option package_design_option_clone(struct package_design_option x) {
    return x;
}
bool package_design_option_equal(struct package_design_option a, struct package_design_option b) {
    return a.some == b.some && (!a.some || package_design_equal(&a.value, &b.value));
}
int package_design_option_compare(struct package_design_option a, struct package_design_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return package_design_compare(&a.value, &b.value);
}
struct slice_slice_pair_imported_names_map slice_slice_pair_imported_names_map_clone(struct slice_slice_pair_imported_names_map x) {
    struct slice_slice_pair_imported_names_map copy = COPY(x);
    EACH (item, copy) {
        item->value = imported_names_clone(&item->value);
    }
    return copy;
}
bool slice_slice_pair_imported_names_map_equal(struct slice_slice_pair_imported_names_map a, struct slice_slice_pair_imported_names_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && imported_names_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_slice_pair_imported_names_map_compare(struct slice_slice_pair_imported_names_map a, struct slice_slice_pair_imported_names_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = imported_names_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_package_step_pair size_package_step_pair_clone(const struct size_package_step_pair *x) {
    return *x;
}
bool size_package_step_pair_equal(const struct size_package_step_pair *a, const struct size_package_step_pair *b) {
    return a->first == b->first && package_step_equal(&a->second, &b->second);
}
int size_package_step_pair_compare(const struct size_package_step_pair *a, const struct size_package_step_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : package_step_compare(&a->second, &b->second);
}
struct ast_file_compile_error_list_result ast_file_compile_error_list_result_clone(const struct ast_file_compile_error_list_result *x) {
    struct ast_file_compile_error_list_result copy = *x;
    if (copy.ok) copy.value = ast_file_clone(&copy.value);
    if (!copy.ok) copy.error = compile_error_list_clone(copy.error);
    return copy;
}
bool ast_file_compile_error_list_result_equal(const struct ast_file_compile_error_list_result *a, const struct ast_file_compile_error_list_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? ast_file_equal(&a->value, &b->value) : compile_error_list_equal(a->error, b->error);
}
int ast_file_compile_error_list_result_compare(const struct ast_file_compile_error_list_result *a, const struct ast_file_compile_error_list_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? ast_file_compare(&a->value, &b->value) : compile_error_list_compare(a->error, b->error);
}
struct ast_file_compile_error_list_result_sources_sources_pair ast_file_compile_error_list_result_sources_sources_pair_clone(const struct ast_file_compile_error_list_result_sources_sources_pair *x) {
    struct ast_file_compile_error_list_result_sources_sources_pair copy = *x;
    copy.first = ast_file_compile_error_list_result_clone(&copy.first);
    copy.second = sources_sources_clone(&copy.second);
    return copy;
}
bool ast_file_compile_error_list_result_sources_sources_pair_equal(const struct ast_file_compile_error_list_result_sources_sources_pair *a, const struct ast_file_compile_error_list_result_sources_sources_pair *b) {
    return ast_file_compile_error_list_result_equal(&a->first, &b->first) && sources_sources_equal(&a->second, &b->second);
}
int ast_file_compile_error_list_result_sources_sources_pair_compare(const struct ast_file_compile_error_list_result_sources_sources_pair *a, const struct ast_file_compile_error_list_result_sources_sources_pair *b) {
    int order = ast_file_compile_error_list_result_compare(&a->first, &b->first);
    return order ? order : sources_sources_compare(&a->second, &b->second);
}
struct sources_package_list_slice_list_pair sources_package_list_slice_list_pair_clone(const struct sources_package_list_slice_list_pair *x) {
    struct sources_package_list_slice_list_pair copy = *x;
    copy.first = sources_package_list_clone(copy.first);
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool sources_package_list_slice_list_pair_equal(const struct sources_package_list_slice_list_pair *a, const struct sources_package_list_slice_list_pair *b) {
    return sources_package_list_equal(a->first, b->first) && slice_list_equal(a->second, b->second);
}
int sources_package_list_slice_list_pair_compare(const struct sources_package_list_slice_list_pair *a, const struct sources_package_list_slice_list_pair *b) {
    int order = sources_package_list_compare(a->first, b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct design_source_sources_package_pair_list design_source_sources_package_pair_list_clone(struct design_source_sources_package_pair_list x) {
    struct design_source_sources_package_pair_list copy = COPY(x);
    return copy;
}
bool design_source_sources_package_pair_list_equal(struct design_source_sources_package_pair_list a, struct design_source_sources_package_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(design_source_sources_package_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int design_source_sources_package_pair_list_compare(struct design_source_sources_package_pair_list a, struct design_source_sources_package_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = design_source_sources_package_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct design_source_sources_package_pair design_source_sources_package_pair_clone(const struct design_source_sources_package_pair *x) {
    return *x;
}
bool design_source_sources_package_pair_equal(const struct design_source_sources_package_pair *a, const struct design_source_sources_package_pair *b) {
    return design_source_equal(&a->first, &b->first) && sources_package_equal(&a->second, &b->second);
}
int design_source_sources_package_pair_compare(const struct design_source_sources_package_pair *a, const struct design_source_sources_package_pair *b) {
    int order = design_source_compare(&a->first, &b->first);
    return order ? order : sources_package_compare(&a->second, &b->second);
}
struct slice_termination_open_pair_list slice_termination_open_pair_list_clone(struct slice_termination_open_pair_list x) {
    struct slice_termination_open_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_termination_open_pair_clone(item);
    return copy;
}
bool slice_termination_open_pair_list_equal(struct slice_termination_open_pair_list a, struct slice_termination_open_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_termination_open_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_termination_open_pair_list_compare(struct slice_termination_open_pair_list a, struct slice_termination_open_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_termination_open_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_termination_open_pair slice_termination_open_pair_clone(const struct slice_termination_open_pair *x) {
    struct slice_termination_open_pair copy = *x;
    copy.second = termination_open_clone(&copy.second);
    return copy;
}
bool slice_termination_open_pair_equal(const struct slice_termination_open_pair *a, const struct slice_termination_open_pair *b) {
    return slice_equal(a->first, b->first) && termination_open_equal(&a->second, &b->second);
}
int slice_termination_open_pair_compare(const struct slice_termination_open_pair *a, const struct slice_termination_open_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : termination_open_compare(&a->second, &b->second);
}
struct sites_ref_sources_sources_ref_pair sites_ref_sources_sources_ref_pair_clone(struct sites_ref_sources_sources_ref_pair x) {
    return x;
}
bool sites_ref_sources_sources_ref_pair_equal(struct sites_ref_sources_sources_ref_pair a, struct sites_ref_sources_sources_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && sites_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && sources_sources_equal(a.second, b.second)));
}
int sites_ref_sources_sources_ref_pair_compare(struct sites_ref_sources_sources_ref_pair a, struct sites_ref_sources_sources_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : sites_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : sources_sources_compare(a.second, b.second));
}
struct apple_only_x13 apple_only_x13_clone(const struct apple_only_x13 *x) {
    struct apple_only_x13 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = apple_only_clone(&copy.at[i]);
    return copy;
}
bool apple_only_x13_equal(const struct apple_only_x13 *a, const struct apple_only_x13 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(apple_only_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int apple_only_x13_compare(const struct apple_only_x13 *a, const struct apple_only_x13 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = apple_only_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_web_provider_slice_result_map size_web_provider_slice_result_map_clone(struct size_web_provider_slice_result_map x) {
    struct size_web_provider_slice_result_map copy = COPY(x);
    return copy;
}
bool size_web_provider_slice_result_map_equal(struct size_web_provider_slice_result_map a, struct size_web_provider_slice_result_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && web_provider_slice_result_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_web_provider_slice_result_map_compare(struct size_web_provider_slice_result_map a, struct size_web_provider_slice_result_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = web_provider_slice_result_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct web_provider_option web_provider_option_clone(struct web_provider_option x) {
    return x;
}
bool web_provider_option_equal(struct web_provider_option a, struct web_provider_option b) {
    return a.some == b.some && (!a.some || web_provider_equal(&a.value, &b.value));
}
int web_provider_option_compare(struct web_provider_option a, struct web_provider_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return web_provider_compare(&a.value, &b.value);
}
struct slice_selected_declaration_pair slice_selected_declaration_pair_clone(const struct slice_selected_declaration_pair *x) {
    struct slice_selected_declaration_pair copy = *x;
    copy.second = selected_declaration_clone(&copy.second);
    return copy;
}
bool slice_selected_declaration_pair_equal(const struct slice_selected_declaration_pair *a, const struct slice_selected_declaration_pair *b) {
    return slice_equal(a->first, b->first) && selected_declaration_equal(&a->second, &b->second);
}
int slice_selected_declaration_pair_compare(const struct slice_selected_declaration_pair *a, const struct slice_selected_declaration_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : selected_declaration_compare(&a->second, &b->second);
}
struct slice_selected_declaration_pair_option slice_selected_declaration_pair_option_clone(struct slice_selected_declaration_pair_option x) {
    struct slice_selected_declaration_pair_option copy = x;
    if (copy.some) copy.value = slice_selected_declaration_pair_clone(&copy.value);
    return copy;
}
bool slice_selected_declaration_pair_option_equal(struct slice_selected_declaration_pair_option a, struct slice_selected_declaration_pair_option b) {
    return a.some == b.some && (!a.some || slice_selected_declaration_pair_equal(&a.value, &b.value));
}
int slice_selected_declaration_pair_option_compare(struct slice_selected_declaration_pair_option a, struct slice_selected_declaration_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_selected_declaration_pair_compare(&a.value, &b.value);
}
struct watch_entry_option watch_entry_option_clone(struct watch_entry_option x) {
    struct watch_entry_option copy = x;
    if (copy.some) copy.value = watch_entry_clone(&copy.value);
    return copy;
}
bool watch_entry_option_equal(struct watch_entry_option a, struct watch_entry_option b) {
    return a.some == b.some && (!a.some || watch_entry_equal(&a.value, &b.value));
}
int watch_entry_option_compare(struct watch_entry_option a, struct watch_entry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return watch_entry_compare(&a.value, &b.value);
}
struct size_size_pair_members_part_list_map size_size_pair_members_part_list_map_clone(struct size_size_pair_members_part_list_map x) {
    struct size_size_pair_members_part_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = members_part_list_clone(item->value);
    }
    return copy;
}
bool size_size_pair_members_part_list_map_equal(struct size_size_pair_members_part_list_map a, struct size_size_pair_members_part_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_pair_equal(a.at[i].key, b.at[i].key) && members_part_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_size_pair_members_part_list_map_compare(struct size_size_pair_members_part_list_map a, struct size_size_pair_members_part_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = members_part_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_compile_error_pair_list bool_compile_error_pair_list_clone(struct bool_compile_error_pair_list x) {
    struct bool_compile_error_pair_list copy = COPY(x);
    EACH (item, copy) *item = bool_compile_error_pair_clone(item);
    return copy;
}
bool bool_compile_error_pair_list_equal(struct bool_compile_error_pair_list a, struct bool_compile_error_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bool_compile_error_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int bool_compile_error_pair_list_compare(struct bool_compile_error_pair_list a, struct bool_compile_error_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bool_compile_error_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct compile_error_list_bool_compile_error_pair_list_pair compile_error_list_bool_compile_error_pair_list_pair_clone(const struct compile_error_list_bool_compile_error_pair_list_pair *x) {
    struct compile_error_list_bool_compile_error_pair_list_pair copy = *x;
    copy.first = compile_error_list_clone(copy.first);
    copy.second = bool_compile_error_pair_list_clone(copy.second);
    return copy;
}
bool compile_error_list_bool_compile_error_pair_list_pair_equal(const struct compile_error_list_bool_compile_error_pair_list_pair *a, const struct compile_error_list_bool_compile_error_pair_list_pair *b) {
    return compile_error_list_equal(a->first, b->first) && bool_compile_error_pair_list_equal(a->second, b->second);
}
int compile_error_list_bool_compile_error_pair_list_pair_compare(const struct compile_error_list_bool_compile_error_pair_list_pair *a, const struct compile_error_list_bool_compile_error_pair_list_pair *b) {
    int order = compile_error_list_compare(a->first, b->first);
    return order ? order : bool_compile_error_pair_list_compare(a->second, b->second);
}
struct bool_compile_error_pair bool_compile_error_pair_clone(const struct bool_compile_error_pair *x) {
    struct bool_compile_error_pair copy = *x;
    copy.second = compile_error_clone(&copy.second);
    return copy;
}
bool bool_compile_error_pair_equal(const struct bool_compile_error_pair *a, const struct bool_compile_error_pair *b) {
    return a->first == b->first && compile_error_equal(&a->second, &b->second);
}
int bool_compile_error_pair_compare(const struct bool_compile_error_pair *a, const struct bool_compile_error_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : compile_error_compare(&a->second, &b->second);
}
struct lowered_plan_source_map_option_pair_compile_error_list_result lowered_plan_source_map_option_pair_compile_error_list_result_clone(const struct lowered_plan_source_map_option_pair_compile_error_list_result *x) {
    struct lowered_plan_source_map_option_pair_compile_error_list_result copy = *x;
    if (copy.ok) copy.value = lowered_plan_source_map_option_pair_clone(&copy.value);
    if (!copy.ok) copy.error = compile_error_list_clone(copy.error);
    return copy;
}
bool lowered_plan_source_map_option_pair_compile_error_list_result_equal(const struct lowered_plan_source_map_option_pair_compile_error_list_result *a, const struct lowered_plan_source_map_option_pair_compile_error_list_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? lowered_plan_source_map_option_pair_equal(&a->value, &b->value) : compile_error_list_equal(a->error, b->error);
}
int lowered_plan_source_map_option_pair_compile_error_list_result_compare(const struct lowered_plan_source_map_option_pair_compile_error_list_result *a, const struct lowered_plan_source_map_option_pair_compile_error_list_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? lowered_plan_source_map_option_pair_compare(&a->value, &b->value) : compile_error_list_compare(a->error, b->error);
}
struct sources_unit_ref_list sources_unit_ref_list_clone(struct sources_unit_ref_list x) {
    struct sources_unit_ref_list copy = COPY(x);
    return copy;
}
bool sources_unit_ref_list_equal(struct sources_unit_ref_list a, struct sources_unit_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && sources_unit_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int sources_unit_ref_list_compare(struct sources_unit_ref_list a, struct sources_unit_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : sources_unit_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct preflight_operation_ref_list preflight_operation_ref_list_clone(struct preflight_operation_ref_list x) {
    struct preflight_operation_ref_list copy = COPY(x);
    return copy;
}
bool preflight_operation_ref_list_equal(struct preflight_operation_ref_list a, struct preflight_operation_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && preflight_operation_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int preflight_operation_ref_list_compare(struct preflight_operation_ref_list a, struct preflight_operation_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : preflight_operation_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct widget_list widget_list_clone(struct widget_list x) {
    struct widget_list copy = COPY(x);
    EACH (item, copy) *item = widget_clone(item);
    return copy;
}
bool widget_list_equal(struct widget_list a, struct widget_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(widget_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int widget_list_compare(struct widget_list a, struct widget_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = widget_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct manifest_slice_preflight_diagnostic_list_u8_list_tuple manifest_slice_preflight_diagnostic_list_u8_list_tuple_clone(const struct manifest_slice_preflight_diagnostic_list_u8_list_tuple *x) {
    struct manifest_slice_preflight_diagnostic_list_u8_list_tuple copy = *x;
    copy.third = preflight_diagnostic_list_clone(copy.third);
    copy.fourth = u8_list_clone(copy.fourth);
    return copy;
}
bool manifest_slice_preflight_diagnostic_list_u8_list_tuple_equal(const struct manifest_slice_preflight_diagnostic_list_u8_list_tuple *a, const struct manifest_slice_preflight_diagnostic_list_u8_list_tuple *b) {
    return manifest_equal(&a->first, &b->first) && slice_equal(a->second, b->second) && preflight_diagnostic_list_equal(a->third, b->third) && u8_list_equal(a->fourth, b->fourth);
}
int manifest_slice_preflight_diagnostic_list_u8_list_tuple_compare(const struct manifest_slice_preflight_diagnostic_list_u8_list_tuple *a, const struct manifest_slice_preflight_diagnostic_list_u8_list_tuple *b) {
    int order = manifest_compare(&a->first, &b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = preflight_diagnostic_list_compare(a->third, b->third);
    return order ? order : u8_list_compare(a->fourth, b->fourth);
}
struct size_package_use_pair_list size_package_use_pair_list_clone(struct size_package_use_pair_list x) {
    struct size_package_use_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_package_use_pair_clone(item);
    return copy;
}
bool size_package_use_pair_list_equal(struct size_package_use_pair_list a, struct size_package_use_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_package_use_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_package_use_pair_list_compare(struct size_package_use_pair_list a, struct size_package_use_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_package_use_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_package_use_pair size_package_use_pair_clone(const struct size_package_use_pair *x) {
    struct size_package_use_pair copy = *x;
    copy.second = package_use_clone(&copy.second);
    return copy;
}
bool size_package_use_pair_equal(const struct size_package_use_pair *a, const struct size_package_use_pair *b) {
    return a->first == b->first && package_use_equal(&a->second, &b->second);
}
int size_package_use_pair_compare(const struct size_package_use_pair *a, const struct size_package_use_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : package_use_compare(&a->second, &b->second);
}
struct activity_list activity_list_clone(struct activity_list x) {
    struct activity_list copy = COPY(x);
    return copy;
}
bool activity_list_equal(struct activity_list a, struct activity_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(activity_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int activity_list_compare(struct activity_list a, struct activity_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = activity_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct requirements_ref_list requirements_ref_list_clone(struct requirements_ref_list x) {
    struct requirements_ref_list copy = COPY(x);
    return copy;
}
bool requirements_ref_list_equal(struct requirements_ref_list a, struct requirements_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && requirements_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int requirements_ref_list_compare(struct requirements_ref_list a, struct requirements_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : requirements_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct manifest_ref_slice_u8_list_triple manifest_ref_slice_u8_list_triple_clone(const struct manifest_ref_slice_u8_list_triple *x) {
    struct manifest_ref_slice_u8_list_triple copy = *x;
    copy.third = u8_list_clone(copy.third);
    return copy;
}
bool manifest_ref_slice_u8_list_triple_equal(const struct manifest_ref_slice_u8_list_triple *a, const struct manifest_ref_slice_u8_list_triple *b) {
    return (a->first == b->first || (a->first && b->first && manifest_equal(a->first, b->first))) && slice_equal(a->second, b->second) && u8_list_equal(a->third, b->third);
}
int manifest_ref_slice_u8_list_triple_compare(const struct manifest_ref_slice_u8_list_triple *a, const struct manifest_ref_slice_u8_list_triple *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : manifest_compare(a->first, b->first));
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : u8_list_compare(a->third, b->third);
}
struct manifest_u8_list_pair manifest_u8_list_pair_clone(const struct manifest_u8_list_pair *x) {
    struct manifest_u8_list_pair copy = *x;
    copy.second = u8_list_clone(copy.second);
    return copy;
}
bool manifest_u8_list_pair_equal(const struct manifest_u8_list_pair *a, const struct manifest_u8_list_pair *b) {
    return manifest_equal(&a->first, &b->first) && u8_list_equal(a->second, b->second);
}
int manifest_u8_list_pair_compare(const struct manifest_u8_list_pair *a, const struct manifest_u8_list_pair *b) {
    int order = manifest_compare(&a->first, &b->first);
    return order ? order : u8_list_compare(a->second, b->second);
}
struct u32_u32_u32_option_image_sources_part_tuple u32_u32_u32_option_image_sources_part_tuple_clone(struct u32_u32_u32_option_image_sources_part_tuple x) {
    return x;
}
bool u32_u32_u32_option_image_sources_part_tuple_equal(struct u32_u32_u32_option_image_sources_part_tuple a, struct u32_u32_u32_option_image_sources_part_tuple b) {
    return a.first == b.first && a.second == b.second && u32_option_equal(a.third, b.third) && a.fourth == b.fourth;
}
int u32_u32_u32_option_image_sources_part_tuple_compare(struct u32_u32_u32_option_image_sources_part_tuple a, struct u32_u32_u32_option_image_sources_part_tuple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = u32_option_compare(a.third, b.third);
    return order ? order : (a.fourth > b.fourth) - (a.fourth < b.fourth);
}
struct apple_only_list apple_only_list_clone(struct apple_only_list x) {
    struct apple_only_list copy = COPY(x);
    EACH (item, copy) *item = apple_only_clone(item);
    return copy;
}
bool apple_only_list_equal(struct apple_only_list a, struct apple_only_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(apple_only_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int apple_only_list_compare(struct apple_only_list a, struct apple_only_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = apple_only_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int map_declaration_slice_pair_order(const void *a, const void *b) {
    return map_declaration_slice_pair_compare((*(const struct map_declaration_slice_pair *)a), (*(const struct map_declaration_slice_pair *)b));
}
int u32_u32_u32_option_image_sources_part_tuple_order(const void *a, const void *b) {
    return u32_u32_u32_option_image_sources_part_tuple_compare((*(const struct u32_u32_u32_option_image_sources_part_tuple *)a), (*(const struct u32_u32_u32_option_image_sources_part_tuple *)b));
}
