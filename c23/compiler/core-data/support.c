// Copies, equality and order of the types of core-data.h.
#include "core-data.h"

struct observers observers_clone(const struct observers *x) {
    struct observers copy = *x;
    copy.first = size_slice_pair_list_x1_clone(&copy.first);
    copy.second = size_u32_option_pair_list_x1_clone(&copy.second);
    return copy;
}
bool observers_equal(const struct observers *a, const struct observers *b) {
    return size_slice_pair_list_x1_equal(&a->first, &b->first) && size_u32_option_pair_list_x1_equal(&a->second, &b->second);
}
int observers_compare(const struct observers *a, const struct observers *b) {
    int order = size_slice_pair_list_x1_compare(&a->first, &b->first);
    return order ? order : size_u32_option_pair_list_x1_compare(&a->second, &b->second);
}
struct size_bool_core_data_failure_option_triple_list size_bool_core_data_failure_option_triple_list_clone(struct size_bool_core_data_failure_option_triple_list x) {
    struct size_bool_core_data_failure_option_triple_list copy = COPY(x);
    EACH (item, copy) *item = size_bool_core_data_failure_option_triple_clone(item);
    return copy;
}
bool size_bool_core_data_failure_option_triple_list_equal(struct size_bool_core_data_failure_option_triple_list a, struct size_bool_core_data_failure_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_bool_core_data_failure_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_bool_core_data_failure_option_triple_list_compare(struct size_bool_core_data_failure_option_triple_list a, struct size_bool_core_data_failure_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_bool_core_data_failure_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mutation_effects mutation_effects_clone(const struct mutation_effects *x) {
    struct mutation_effects copy = *x;
    copy.flags = size_bool_core_data_failure_option_triple_list_clone(copy.flags);
    copy.value = u32_plan_value_pair_option_clone(copy.value);
    copy.refresh = size_list_clone(copy.refresh);
    copy.keys = size_plan_value_pair_list_clone(copy.keys);
    return copy;
}
bool mutation_effects_equal(const struct mutation_effects *a, const struct mutation_effects *b) {
    return size_bool_core_data_failure_option_triple_list_equal(a->flags, b->flags) && u32_plan_value_pair_option_equal(a->value, b->value) && size_list_equal(a->refresh, b->refresh) && size_plan_value_pair_list_equal(a->keys, b->keys) && any_equal(a->prepared, b->prepared);
}
int mutation_effects_compare(const struct mutation_effects *a, const struct mutation_effects *b) {
    int order = size_bool_core_data_failure_option_triple_list_compare(a->flags, b->flags);
    if (!order) order = u32_plan_value_pair_option_compare(a->value, b->value);
    if (!order) order = size_list_compare(a->refresh, b->refresh);
    if (!order) order = size_plan_value_pair_list_compare(a->keys, b->keys);
    return order ? order : any_compare(a->prepared, b->prepared);
}
struct owner_links owner_links_clone(const struct owner_links *x) {
    return *x;
}
bool owner_links_equal(const struct owner_links *a, const struct owner_links *b) {
    return a->declaration == b->declaration && a->rows == b->rows && a->truncate == b->truncate && a->entries == b->entries && a->update == b->update;
}
int owner_links_compare(const struct owner_links *a, const struct owner_links *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct resource_list resource_list_clone(struct resource_list x) {
    struct resource_list copy = COPY(x);
    EACH (item, copy) *item = resource_clone(item);
    return copy;
}
bool resource_list_equal(struct resource_list a, struct resource_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(resource_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int resource_list_compare(struct resource_list a, struct resource_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = resource_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resource_rows resource_rows_clone(const struct resource_rows *x) {
    struct resource_rows copy = *x;
    copy.rows = resource_list_clone(copy.rows);
    return copy;
}
bool resource_rows_equal(const struct resource_rows *a, const struct resource_rows *b) {
    return resource_list_equal(a->rows, b->rows) && (a->owners == b->owners || (a->owners && b->owners && owner_links_equal(a->owners, b->owners))) && a->project == b->project && a->since == b->since;
}
int resource_rows_compare(const struct resource_rows *a, const struct resource_rows *b) {
    int order = resource_list_compare(a->rows, b->rows);
    if (!order) order = (!a->owners || !b->owners ? !!a->owners - !!b->owners : owner_links_compare(a->owners, b->owners));
    if (!order) order = 0;
    return order ? order : (a->since > b->since) - (a->since < b->since);
}
struct heard heard_clone(const struct heard *x) {
    struct heard copy = *x;
    switch (copy.kind) {
    case HEARD_ANSWER:
        copy.answer.second = u8_list_slice_option_pair_option_clone(copy.answer.second);
        break;
    default:
        break;
    }
    return copy;
}
bool heard_equal(const struct heard *a, const struct heard *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case HEARD_ANSWER:
        return a->answer.first == b->answer.first && u8_list_slice_option_pair_option_equal(a->answer.second, b->answer.second);
    default:
        return true;
    }
}
int heard_compare(const struct heard *a, const struct heard *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case HEARD_ANSWER: {
        int order = (a->answer.first > b->answer.first) - (a->answer.first < b->answer.first);
        return order ? order : u8_list_slice_option_pair_option_compare(a->answer.second, b->answer.second);
    }
    default:
        return 0;
    }
}
struct feeds_feed feeds_feed_clone(const struct feeds_feed *x) {
    struct feeds_feed copy = *x;
    copy.body = u8_list_option_clone(copy.body);
    return copy;
}
bool feeds_feed_equal(const struct feeds_feed *a, const struct feeds_feed *b) {
    return a->resource == b->resource && f64_option_equal(a->due, b->due) && a->open == b->open && a->stale == b->stale && u8_list_option_equal(a->body, b->body) && slice_option_equal(a->tag, b->tag) && a->asked == b->asked && a->held == b->held && a->lost == b->lost && bool_option_equal(a->holds, b->holds) && a->failures == b->failures;
}
int feeds_feed_compare(const struct feeds_feed *a, const struct feeds_feed *b) {
    int order = (a->resource > b->resource) - (a->resource < b->resource);
    if (!order) order = f64_option_compare(a->due, b->due);
    if (!order) order = (a->open > b->open) - (a->open < b->open);
    if (!order) order = (a->stale > b->stale) - (a->stale < b->stale);
    if (!order) order = u8_list_option_compare(a->body, b->body);
    if (!order) order = slice_option_compare(a->tag, b->tag);
    if (!order) order = (a->asked > b->asked) - (a->asked < b->asked);
    if (!order) order = (a->held > b->held) - (a->held < b->held);
    if (!order) order = (a->lost > b->lost) - (a->lost < b->lost);
    if (!order) order = bool_option_compare(a->holds, b->holds);
    return order ? order : (a->failures > b->failures) - (a->failures < b->failures);
}
struct feeds_feed_list feeds_feed_list_clone(struct feeds_feed_list x) {
    struct feeds_feed_list copy = COPY(x);
    EACH (item, copy) *item = feeds_feed_clone(item);
    return copy;
}
bool feeds_feed_list_equal(struct feeds_feed_list a, struct feeds_feed_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(feeds_feed_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int feeds_feed_list_compare(struct feeds_feed_list a, struct feeds_feed_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = feeds_feed_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct feeds feeds_clone(const struct feeds *x) {
    struct feeds copy = *x;
    copy.rows = feeds_feed_list_clone(copy.rows);
    return copy;
}
bool feeds_equal(const struct feeds *a, const struct feeds *b) {
    return feeds_feed_list_equal(a->rows, b->rows) && a->hidden == b->hidden && a->focused == b->focused;
}
int feeds_compare(const struct feeds *a, const struct feeds *b) {
    int order = feeds_feed_list_compare(a->rows, b->rows);
    if (!order) order = (a->hidden > b->hidden) - (a->hidden < b->hidden);
    return order ? order : (a->focused > b->focused) - (a->focused < b->focused);
}
struct delivery_facts delivery_facts_clone(const struct delivery_facts *x) {
    struct delivery_facts copy = *x;
    copy.interpreted = slice_list_clone(copy.interpreted);
    return copy;
}
bool delivery_facts_equal(const struct delivery_facts *a, const struct delivery_facts *b) {
    return slice_equal(a->stream, b->stream) && a->seq == b->seq && a->embedded_seq == b->embedded_seq && a->staged == b->staged && bool_option_equal(a->production, b->production) && a->check_status == b->check_status && slice_equal(a->sunset, b->sunset) && slice_list_equal(a->interpreted, b->interpreted) && slice_equal(a->compatibility_id, b->compatibility_id) && slice_equal(a->version, b->version) && slice_equal(a->build_number, b->build_number);
}
int delivery_facts_compare(const struct delivery_facts *a, const struct delivery_facts *b) {
    int order = slice_compare(a->stream, b->stream);
    if (!order) order = (a->seq > b->seq) - (a->seq < b->seq);
    if (!order) order = (a->embedded_seq > b->embedded_seq) - (a->embedded_seq < b->embedded_seq);
    if (!order) order = (a->staged > b->staged) - (a->staged < b->staged);
    if (!order) order = bool_option_compare(a->production, b->production);
    if (!order) order = (a->check_status > b->check_status) - (a->check_status < b->check_status);
    if (!order) order = slice_compare(a->sunset, b->sunset);
    if (!order) order = slice_list_compare(a->interpreted, b->interpreted);
    if (!order) order = slice_compare(a->compatibility_id, b->compatibility_id);
    if (!order) order = slice_compare(a->version, b->version);
    return order ? order : slice_compare(a->build_number, b->build_number);
}
struct host_facts host_facts_clone(const struct host_facts *x) {
    struct host_facts copy = *x;
#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
    copy.preferred_languages = slice_list_clone(copy.preferred_languages);
#endif
    copy.delivery = delivery_facts_clone(&copy.delivery);
    copy.surfaces = slice_slice_map_clone(copy.surfaces);
    return copy;
}
bool host_facts_equal(const struct host_facts *a, const struct host_facts *b) {
    return a->epoch_at_zero == b->epoch_at_zero
        && a->utc_offset == b->utc_offset
        && slice_equal(a->locale, b->locale)
        && slice_equal(a->format_locale, b->format_locale)
#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
        && slice_list_equal(a->preferred_languages, b->preferred_languages)
#endif
        && slice_equal(a->resolved_locale, b->resolved_locale)
        && slice_equal(a->time_zone, b->time_zone)
        && a->seed == b->seed
        && delivery_facts_equal(&a->delivery, &b->delivery)
        && a->activities_linked == b->activities_linked
        && page_page_option_equal(a->window_page, b->window_page)
#if EXACT_HOST_APPKIT || !EXACT_CORE_PRODUCT
        && slice_option_equal(a->window_name, b->window_name)
#endif
        && slice_option_equal(a->activities_json, b->activities_json)
#if EXACT_VIDEO_PICTURE
        && a->floats_video == b->floats_video
#endif
        && slice_slice_map_equal(a->surfaces, b->surfaces);
}
int host_facts_compare(const struct host_facts *a, const struct host_facts *b) {
    int order = 0;
    if (!order) order = (a->epoch_at_zero > b->epoch_at_zero) - (a->epoch_at_zero < b->epoch_at_zero);
    if (!order) order = (a->utc_offset > b->utc_offset) - (a->utc_offset < b->utc_offset);
    if (!order) order = slice_compare(a->locale, b->locale);
    if (!order) order = slice_compare(a->format_locale, b->format_locale);
#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
    if (!order) order = slice_list_compare(a->preferred_languages, b->preferred_languages);
#endif
    if (!order) order = slice_compare(a->resolved_locale, b->resolved_locale);
    if (!order) order = slice_compare(a->time_zone, b->time_zone);
    if (!order) order = (a->seed > b->seed) - (a->seed < b->seed);
    if (!order) order = delivery_facts_compare(&a->delivery, &b->delivery);
    if (!order) order = (a->activities_linked > b->activities_linked) - (a->activities_linked < b->activities_linked);
    if (!order) order = page_page_option_compare(a->window_page, b->window_page);
#if EXACT_HOST_APPKIT || !EXACT_CORE_PRODUCT
    if (!order) order = slice_option_compare(a->window_name, b->window_name);
#endif
    if (!order) order = slice_option_compare(a->activities_json, b->activities_json);
#if EXACT_VIDEO_PICTURE
    if (!order) order = (a->floats_video > b->floats_video) - (a->floats_video < b->floats_video);
#endif
    if (!order) order = slice_slice_map_compare(a->surfaces, b->surfaces);
    return order;
}
struct json_reader json_reader_clone(const struct json_reader *x) {
    struct json_reader copy = *x;
    copy.bytes = u8_list_clone(copy.bytes);
    copy.items = plan_value_list_clone(copy.items);
    return copy;
}
bool json_reader_equal(const struct json_reader *a, const struct json_reader *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && slice_equal(a->text, b->text) && u8_list_equal(a->bytes, b->bytes) && a->at == b->at && bool_option_equal(a->linked, b->linked) && a->build == b->build && slice_equal(a->scratch, b->scratch) && plan_value_list_equal(a->items, b->items);
}
int json_reader_compare(const struct json_reader *a, const struct json_reader *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = u8_list_compare(a->bytes, b->bytes);
    if (!order) order = (a->at > b->at) - (a->at < b->at);
    if (!order) order = bool_option_compare(a->linked, b->linked);
    if (!order) order = (a->build > b->build) - (a->build < b->build);
    if (!order) order = slice_compare(a->scratch, b->scratch);
    return order ? order : plan_value_list_compare(a->items, b->items);
}
struct fetch_failures fetch_failures_clone(const struct fetch_failures *x) {
    return *x;
}
bool fetch_failures_equal(const struct fetch_failures *a, const struct fetch_failures *b) {
    return a->decode == b->decode && a->http_reason == b->http_reason;
}
int fetch_failures_compare(const struct fetch_failures *a, const struct fetch_failures *b) {
    int order = 0;
    return order ? order : 0;
}
struct fetch_link fetch_link_clone(const struct fetch_link *x) {
    return *x;
}
bool fetch_link_equal(const struct fetch_link *a, const struct fetch_link *b) {
    return a->request == b->request && a->page == b->page && a->reply == b->reply && (a->failure == b->failure || (a->failure && b->failure && fetch_failures_equal(a->failure, b->failure)));
}
int fetch_link_compare(const struct fetch_link *a, const struct fetch_link *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : (!a->failure || !b->failure ? !!a->failure - !!b->failure : fetch_failures_compare(a->failure, b->failure));
}
struct http_request http_request_clone(const struct http_request *x) {
    struct http_request copy = *x;
    copy.headers = slice_slice_pair_list_clone(copy.headers);
    copy.body = u8_list_clone(copy.body);
    return copy;
}
bool http_request_equal(const struct http_request *a, const struct http_request *b) {
    return slice_equal(a->method, b->method) && slice_equal(a->url, b->url) && slice_slice_pair_list_equal(a->headers, b->headers) && u8_list_equal(a->body, b->body);
}
int http_request_compare(const struct http_request *a, const struct http_request *b) {
    int order = slice_compare(a->method, b->method);
    if (!order) order = slice_compare(a->url, b->url);
    if (!order) order = slice_slice_pair_list_compare(a->headers, b->headers);
    return order ? order : u8_list_compare(a->body, b->body);
}
struct http_work http_work_clone(const struct http_work *x) {
    struct http_work copy = *x;
    copy.request = http_request_clone(&copy.request);
    return copy;
}
bool http_work_equal(const struct http_work *a, const struct http_work *b) {
    return slice_equal(a->target, b->target) && http_request_equal(&a->request, &b->request) && a->forced == b->forced && a->cacheable == b->cacheable && u32_option_equal(a->timeout, b->timeout);
}
int http_work_compare(const struct http_work *a, const struct http_work *b) {
    int order = slice_compare(a->target, b->target);
    if (!order) order = http_request_compare(&a->request, &b->request);
    if (!order) order = (a->forced > b->forced) - (a->forced < b->forced);
    if (!order) order = (a->cacheable > b->cacheable) - (a->cacheable < b->cacheable);
    return order ? order : u32_option_compare(a->timeout, b->timeout);
}
struct core_data_capability core_data_capability_clone(const struct core_data_capability *x) {
    return *x;
}
bool core_data_capability_equal(const struct core_data_capability *a, const struct core_data_capability *b) {
    return a->ticket == b->ticket && capability_record_equal(&a->record, &b->record);
}
int core_data_capability_compare(const struct core_data_capability *a, const struct core_data_capability *b) {
    int order = (a->ticket > b->ticket) - (a->ticket < b->ticket);
    return order ? order : capability_record_compare(&a->record, &b->record);
}
struct issued_http issued_http_clone(const struct issued_http *x) {
    struct issued_http copy = *x;
    copy.work = http_work_clone(&copy.work);
    return copy;
}
bool issued_http_equal(const struct issued_http *a, const struct issued_http *b) {
    return core_data_capability_equal(&a->capability, &b->capability) && http_work_equal(&a->work, &b->work);
}
int issued_http_compare(const struct issued_http *a, const struct issued_http *b) {
    int order = core_data_capability_compare(&a->capability, &b->capability);
    return order ? order : http_work_compare(&a->work, &b->work);
}
struct kept_measured kept_measured_clone(const struct kept_measured *x) {
    struct kept_measured copy = *x;
    copy.value = plan_value_clone(&copy.value);
    return copy;
}
bool kept_measured_equal(const struct kept_measured *a, const struct kept_measured *b) {
    return plan_value_equal(&a->value, &b->value) && a->bytes == b->bytes;
}
int kept_measured_compare(const struct kept_measured *a, const struct kept_measured *b) {
    int order = plan_value_compare(&a->value, &b->value);
    return order ? order : (a->bytes > b->bytes) - (a->bytes < b->bytes);
}
struct kept_entry kept_entry_clone(const struct kept_entry *x) {
    struct kept_entry copy = *x;
    copy.value = plan_value_clone(&copy.value);
    return copy;
}
bool kept_entry_equal(const struct kept_entry *a, const struct kept_entry *b) {
    return u8_x32_equal(&a->key, &b->key) && plan_value_equal(&a->value, &b->value) && slice_option_equal(a->etag, b->etag) && slice_option_equal(a->last_modified, b->last_modified);
}
int kept_entry_compare(const struct kept_entry *a, const struct kept_entry *b) {
    int order = u8_x32_compare(&a->key, &b->key);
    if (!order) order = plan_value_compare(&a->value, &b->value);
    if (!order) order = slice_option_compare(a->etag, b->etag);
    return order ? order : slice_option_compare(a->last_modified, b->last_modified);
}
struct slice_kept_entry_map slice_kept_entry_map_clone(struct slice_kept_entry_map x) {
    struct slice_kept_entry_map copy = COPY(x);
    EACH (item, copy) {
        item->value = kept_entry_clone(&item->value);
    }
    return copy;
}
bool slice_kept_entry_map_equal(struct slice_kept_entry_map a, struct slice_kept_entry_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && kept_entry_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_kept_entry_map_compare(struct slice_kept_entry_map a, struct slice_kept_entry_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = kept_entry_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct kept_image kept_image_clone(const struct kept_image *x) {
    struct kept_image copy = *x;
    copy.entries = slice_kept_entry_map_clone(copy.entries);
    return copy;
}
bool kept_image_equal(const struct kept_image *a, const struct kept_image *b) {
    return slice_option_equal(a->account_key, b->account_key) && slice_kept_entry_map_equal(a->entries, b->entries);
}
int kept_image_compare(const struct kept_image *a, const struct kept_image *b) {
    int order = slice_option_compare(a->account_key, b->account_key);
    return order ? order : slice_kept_entry_map_compare(a->entries, b->entries);
}
struct retired retired_clone(const struct retired *x) {
    struct retired copy = *x;
    copy.value = u64_list_clone(copy.value);
    return copy;
}
bool retired_equal(const struct retired *a, const struct retired *b) {
    return u64_list_equal(a->value, b->value);
}
int retired_compare(const struct retired *a, const struct retired *b) {
    return u64_list_compare(a->value, b->value);
}
struct core_data_cause core_data_cause_clone(const struct core_data_cause *x) {
    struct core_data_cause copy = *x;
    switch (copy.kind) {
    case CORE_DATA_CAUSE_REPORT:
        copy.report = plan_value_clone(&copy.report);
        break;
    default:
        break;
    }
    return copy;
}
bool core_data_cause_equal(const struct core_data_cause *a, const struct core_data_cause *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_DATA_CAUSE_REPORT:
        return plan_value_equal(&a->report, &b->report);
    default:
        return true;
    }
}
int core_data_cause_compare(const struct core_data_cause *a, const struct core_data_cause *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_DATA_CAUSE_REPORT: {
        return plan_value_compare(&a->report, &b->report);
    }
    default:
        return 0;
    }
}
struct core_data_failure core_data_failure_clone(const struct core_data_failure *x) {
    struct core_data_failure copy = *x;
    copy.first = core_data_cause_clone(&copy.first);
    return copy;
}
bool core_data_failure_equal(const struct core_data_failure *a, const struct core_data_failure *b) {
    return core_data_cause_equal(&a->first, &b->first) && a->second == b->second;
}
int core_data_failure_compare(const struct core_data_failure *a, const struct core_data_failure *b) {
    int order = core_data_cause_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct root_reads root_reads_clone(const struct root_reads *x) {
    struct root_reads copy = *x;
    copy.cells = size_set_clone(copy.cells);
    return copy;
}
bool root_reads_equal(const struct root_reads *a, const struct root_reads *b) {
    return size_set_equal(a->cells, b->cells) && size_size_pair_option_equal(a->derive, b->derive) && a->after_alias == b->after_alias;
}
int root_reads_compare(const struct root_reads *a, const struct root_reads *b) {
    int order = size_set_compare(a->cells, b->cells);
    if (!order) order = size_size_pair_option_compare(a->derive, b->derive);
    return order ? order : (a->after_alias > b->after_alias) - (a->after_alias < b->after_alias);
}
struct core_data_target core_data_target_clone(const struct core_data_target *x) {
    return *x;
}
bool core_data_target_equal(const struct core_data_target *a, const struct core_data_target *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_DATA_TARGET_RESOURCE:
        return a->resource == b->resource;
    case CORE_DATA_TARGET_MEMBER:
        return a->member.family == b->member.family && a->member.id == b->member.id;
    case CORE_DATA_TARGET_MUTATION:
        return a->mutation.index == b->mutation.index && str_id_equal(a->mutation.source, b->mutation.source) && size_option_equal(a->mutation.fetch, b->mutation.fetch);
    default:
        return true;
    }
}
int core_data_target_compare(const struct core_data_target *a, const struct core_data_target *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_DATA_TARGET_RESOURCE: {
        return (a->resource > b->resource) - (a->resource < b->resource);
    }
    case CORE_DATA_TARGET_MEMBER: {
        int order = (a->member.family > b->member.family) - (a->member.family < b->member.family);
        return order ? order : (a->member.id > b->member.id) - (a->member.id < b->member.id);
    }
    case CORE_DATA_TARGET_MUTATION: {
        int order = (a->mutation.index > b->mutation.index) - (a->mutation.index < b->mutation.index);
        if (!order) order = str_id_compare(a->mutation.source, b->mutation.source);
        return order ? order : size_option_compare(a->mutation.fetch, b->mutation.fetch);
    }
    default:
        return 0;
    }
}
struct core_data_call core_data_call_clone(const struct core_data_call *x) {
    struct core_data_call copy = *x;
    copy.args = u8_list_clone(copy.args);
    return copy;
}
bool core_data_call_equal(const struct core_data_call *a, const struct core_data_call *b) {
    return a->forced == b->forced && slice_equal(a->target, b->target) && slice_equal(a->source, b->source) && u8_list_equal(a->args, b->args);
}
int core_data_call_compare(const struct core_data_call *a, const struct core_data_call *b) {
    int order = (a->forced > b->forced) - (a->forced < b->forced);
    if (!order) order = slice_compare(a->target, b->target);
    if (!order) order = slice_compare(a->source, b->source);
    return order ? order : u8_list_compare(a->args, b->args);
}
struct issued issued_clone(const struct issued *x) {
    struct issued copy = *x;
    copy.call = core_data_call_clone(&copy.call);
    return copy;
}
bool issued_equal(const struct issued *a, const struct issued *b) {
    return core_data_capability_equal(&a->capability, &b->capability) && core_data_call_equal(&a->call, &b->call);
}
int issued_compare(const struct issued *a, const struct issued *b) {
    int order = core_data_capability_compare(&a->capability, &b->capability);
    return order ? order : core_data_call_compare(&a->call, &b->call);
}
struct sample_kind sample_kind_clone(const struct sample_kind *x) {
    return *x;
}
bool sample_kind_equal(const struct sample_kind *a, const struct sample_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SAMPLE_KIND_POLL:
        return a->poll == b->poll;
    case SAMPLE_KIND_STREAM:
        return a->stream == b->stream;
#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
    case SAMPLE_KIND_SOCKET:
        return a->socket == b->socket;
#endif
    default:
        return true;
    }
}
int sample_kind_compare(const struct sample_kind *a, const struct sample_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SAMPLE_KIND_POLL: {
        return (a->poll > b->poll) - (a->poll < b->poll);
    }
    case SAMPLE_KIND_STREAM: {
        return (a->stream > b->stream) - (a->stream < b->stream);
    }
#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
    case SAMPLE_KIND_SOCKET: {
        return (a->socket > b->socket) - (a->socket < b->socket);
    }
#endif
    default:
        return 0;
    }
}
struct core_data_baked core_data_baked_clone(const struct core_data_baked *x) {
    struct core_data_baked copy = *x;
    copy.args = plan_value_list_clone(copy.args);
    return copy;
}
bool core_data_baked_equal(const struct core_data_baked *a, const struct core_data_baked *b) {
    return plan_value_list_equal(a->args, b->args) && bytes_equal(a->bytes, b->bytes) && a->ready == b->ready;
}
int core_data_baked_compare(const struct core_data_baked *a, const struct core_data_baked *b) {
    int order = plan_value_list_compare(a->args, b->args);
    if (!order) order = bytes_compare(a->bytes, b->bytes);
    return order ? order : (a->ready > b->ready) - (a->ready < b->ready);
}
struct core_data_baked_option core_data_baked_option_clone(struct core_data_baked_option x) {
    struct core_data_baked_option copy = x;
    if (copy.some) copy.value = core_data_baked_clone(&copy.value);
    return copy;
}
bool core_data_baked_option_equal(struct core_data_baked_option a, struct core_data_baked_option b) {
    return a.some == b.some && (!a.some || core_data_baked_equal(&a.value, &b.value));
}
int core_data_baked_option_compare(struct core_data_baked_option a, struct core_data_baked_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_data_baked_compare(&a.value, &b.value);
}
struct core_data_capability_option core_data_capability_option_clone(struct core_data_capability_option x) {
    return x;
}
bool core_data_capability_option_equal(struct core_data_capability_option a, struct core_data_capability_option b) {
    return a.some == b.some && (!a.some || core_data_capability_equal(&a.value, &b.value));
}
int core_data_capability_option_compare(struct core_data_capability_option a, struct core_data_capability_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_data_capability_compare(&a.value, &b.value);
}
struct http_request_option http_request_option_clone(struct http_request_option x) {
    struct http_request_option copy = x;
    if (copy.some) copy.value = http_request_clone(&copy.value);
    return copy;
}
bool http_request_option_equal(struct http_request_option a, struct http_request_option b) {
    return a.some == b.some && (!a.some || http_request_equal(&a.value, &b.value));
}
int http_request_option_compare(struct http_request_option a, struct http_request_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return http_request_compare(&a.value, &b.value);
}
struct core_data_asked core_data_asked_clone(const struct core_data_asked *x) {
    struct core_data_asked copy = *x;
    copy.asked = plan_value_list_option_clone(copy.asked);
    copy.answered = plan_value_list_option_clone(copy.answered);
    copy.in_flight_http = http_request_option_clone(copy.in_flight_http);
    return copy;
}
bool core_data_asked_equal(const struct core_data_asked *a, const struct core_data_asked *b) {
    return plan_value_list_option_equal(a->asked, b->asked) && plan_value_list_option_equal(a->answered, b->answered) && slice_option_equal(a->failure, b->failure) && core_data_capability_option_equal(a->active, b->active) && a->closed == b->closed && a->unmounted == b->unmounted && http_request_option_equal(a->in_flight_http, b->in_flight_http) && a->reread == b->reread && a->by == b->by;
}
int core_data_asked_compare(const struct core_data_asked *a, const struct core_data_asked *b) {
    int order = plan_value_list_option_compare(a->asked, b->asked);
    if (!order) order = plan_value_list_option_compare(a->answered, b->answered);
    if (!order) order = slice_option_compare(a->failure, b->failure);
    if (!order) order = core_data_capability_option_compare(a->active, b->active);
    if (!order) order = (a->closed > b->closed) - (a->closed < b->closed);
    if (!order) order = (a->unmounted > b->unmounted) - (a->unmounted < b->unmounted);
    if (!order) order = http_request_option_compare(a->in_flight_http, b->in_flight_http);
    if (!order) order = (a->reread > b->reread) - (a->reread < b->reread);
    return order ? order : (a->by > b->by) - (a->by < b->by);
}
struct fetches_row_fetch_link_pair fetches_row_fetch_link_pair_clone(const struct fetches_row_fetch_link_pair *x) {
    return *x;
}
bool fetches_row_fetch_link_pair_equal(const struct fetches_row_fetch_link_pair *a, const struct fetches_row_fetch_link_pair *b) {
    return fetches_row_equal(&a->first, &b->first) && fetch_link_equal(&a->second, &b->second);
}
int fetches_row_fetch_link_pair_compare(const struct fetches_row_fetch_link_pair *a, const struct fetches_row_fetch_link_pair *b) {
    int order = fetches_row_compare(&a->first, &b->first);
    return order ? order : fetch_link_compare(&a->second, &b->second);
}
struct fetches_row_fetch_link_pair_option fetches_row_fetch_link_pair_option_clone(struct fetches_row_fetch_link_pair_option x) {
    return x;
}
bool fetches_row_fetch_link_pair_option_equal(struct fetches_row_fetch_link_pair_option a, struct fetches_row_fetch_link_pair_option b) {
    return a.some == b.some && (!a.some || fetches_row_fetch_link_pair_equal(&a.value, &b.value));
}
int fetches_row_fetch_link_pair_option_compare(struct fetches_row_fetch_link_pair_option a, struct fetches_row_fetch_link_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fetches_row_fetch_link_pair_compare(&a.value, &b.value);
}
struct resource resource_clone(const struct resource *x) {
    struct resource copy = *x;
    copy.placeholder = plan_value_clone(&copy.placeholder);
    copy.baked = core_data_baked_option_clone(copy.baked);
    copy.args = core_eval_step_list_list_clone(copy.args);
    copy.gate = core_eval_step_list_option_clone(copy.gate);
    copy.mount = core_eval_step_list_option_clone(copy.mount);
    copy.held = core_data_asked_clone(&copy.held);
    return copy;
}
bool resource_equal(const struct resource *a, const struct resource *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->source, b->source) && a->ty == b->ty && a->context == b->context && plan_value_equal(&a->placeholder, &b->placeholder) && core_data_baked_option_equal(a->baked, b->baked) && core_eval_step_list_list_equal(a->args, b->args) && core_eval_step_list_option_equal(a->gate, b->gate) && core_eval_step_list_option_equal(a->mount, b->mount) && core_data_asked_equal(&a->held, &b->held) && any_equal(a->family, b->family) && a->binding == b->binding && sample_kind_equal(&a->sample, &b->sample) && fetches_row_fetch_link_pair_option_equal(a->fetch, b->fetch);
}
int resource_compare(const struct resource *a, const struct resource *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->source, b->source);
    if (!order) order = (a->ty > b->ty) - (a->ty < b->ty);
    if (!order) order = (a->context > b->context) - (a->context < b->context);
    if (!order) order = plan_value_compare(&a->placeholder, &b->placeholder);
    if (!order) order = core_data_baked_option_compare(a->baked, b->baked);
    if (!order) order = core_eval_step_list_list_compare(a->args, b->args);
    if (!order) order = core_eval_step_list_option_compare(a->gate, b->gate);
    if (!order) order = core_eval_step_list_option_compare(a->mount, b->mount);
    if (!order) order = core_data_asked_compare(&a->held, &b->held);
    if (!order) order = any_compare(a->family, b->family);
    if (!order) order = (a->binding > b->binding) - (a->binding < b->binding);
    if (!order) order = sample_kind_compare(&a->sample, &b->sample);
    return order ? order : fetches_row_fetch_link_pair_option_compare(a->fetch, b->fetch);
}
struct list_change list_change_clone(const struct list_change *x) {
    return *x;
}
bool list_change_equal(const struct list_change *a, const struct list_change *b) {
    return a->pending == b->pending && a->failed == b->failed && a->current == b->current && a->changed == b->changed && any_equal(a->payload, b->payload);
}
int list_change_compare(const struct list_change *a, const struct list_change *b) {
    int order = (a->pending > b->pending) - (a->pending < b->pending);
    if (!order) order = (a->failed > b->failed) - (a->failed < b->failed);
    if (!order) order = (a->current > b->current) - (a->current < b->current);
    if (!order) order = (a->changed > b->changed) - (a->changed < b->changed);
    return order ? order : any_compare(a->payload, b->payload);
}
struct core_data_work core_data_work_clone(const struct core_data_work *x) {
    struct core_data_work copy = *x;
    switch (copy.kind) {
    case CORE_DATA_WORK_CALL:
        copy.call = core_data_call_clone(&copy.call);
        break;
    case CORE_DATA_WORK_HTTP:
        copy.http = http_work_clone(&copy.http);
        break;
    default:
        break;
    }
    return copy;
}
bool core_data_work_equal(const struct core_data_work *a, const struct core_data_work *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_DATA_WORK_CALL:
        return core_data_call_equal(&a->call, &b->call);
    case CORE_DATA_WORK_HTTP:
        return http_work_equal(&a->http, &b->http);
    default:
        return true;
    }
}
int core_data_work_compare(const struct core_data_work *a, const struct core_data_work *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_DATA_WORK_CALL: {
        return core_data_call_compare(&a->call, &b->call);
    }
    case CORE_DATA_WORK_HTTP: {
        return http_work_compare(&a->http, &b->http);
    }
    default:
        return 0;
    }
}
struct shared_taken shared_taken_clone(const struct shared_taken *x) {
    struct shared_taken copy = *x;
    copy.value = plan_value_clone(&copy.value);
    return copy;
}
bool shared_taken_equal(const struct shared_taken *a, const struct shared_taken *b) {
    return plan_value_equal(&a->value, &b->value) && a->by == b->by;
}
int shared_taken_compare(const struct shared_taken *a, const struct shared_taken *b) {
    int order = plan_value_compare(&a->value, &b->value);
    return order ? order : (a->by > b->by) - (a->by < b->by);
}
struct shared_taken_option shared_taken_option_clone(struct shared_taken_option x) {
    struct shared_taken_option copy = x;
    if (copy.some) copy.value = shared_taken_clone(&copy.value);
    return copy;
}
bool shared_taken_option_equal(struct shared_taken_option a, struct shared_taken_option b) {
    return a.some == b.some && (!a.some || shared_taken_equal(&a.value, &b.value));
}
int shared_taken_option_compare(struct shared_taken_option a, struct shared_taken_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shared_taken_compare(&a.value, &b.value);
}
struct core_data_question core_data_question_clone(const struct core_data_question *x) {
    struct core_data_question copy = *x;
    switch (copy.kind) {
    case CORE_DATA_QUESTION_SAMPLE:
        copy.sample = plan_value_clone(&copy.sample);
        break;
    case CORE_DATA_QUESTION_BAKED:
        copy.baked.args = plan_value_list_clone(copy.baked.args);
        copy.baked.value = plan_value_clone(&copy.baked.value);
        break;
    case CORE_DATA_QUESTION_UNMOUNT:
        copy.unmount = plan_value_clone(&copy.unmount);
        break;
    case CORE_DATA_QUESTION_REUSE:
        copy.reuse.args = plan_value_list_clone(copy.reuse.args);
        break;
    case CORE_DATA_QUESTION_REREAD:
        copy.reread = plan_value_list_clone(copy.reread);
        break;
    case CORE_DATA_QUESTION_REJECTED:
        copy.rejected.args = plan_value_list_clone(copy.rejected.args);
        copy.rejected.cause = core_data_failure_clone(&copy.rejected.cause);
        break;
    case CORE_DATA_QUESTION_ASK:
        copy.ask.args = plan_value_list_clone(copy.ask.args);
        copy.ask.work = core_data_work_clone(&copy.ask.work);
        copy.ask.taken = shared_taken_option_clone(copy.ask.taken);
        break;
    default:
        break;
    }
    return copy;
}
bool core_data_question_equal(const struct core_data_question *a, const struct core_data_question *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_DATA_QUESTION_SAMPLE:
        return plan_value_equal(&a->sample, &b->sample);
    case CORE_DATA_QUESTION_BAKED:
        return plan_value_list_equal(a->baked.args, b->baked.args) && plan_value_equal(&a->baked.value, &b->baked.value);
    case CORE_DATA_QUESTION_FAMILY:
        return list_change_equal(&a->family, &b->family);
    case CORE_DATA_QUESTION_PAGES:
        return list_change_equal(&a->pages, &b->pages);
    case CORE_DATA_QUESTION_UNMOUNT:
        return plan_value_equal(&a->unmount, &b->unmount);
    case CORE_DATA_QUESTION_REUSE:
        return plan_value_list_equal(a->reuse.args, b->reuse.args);
    case CORE_DATA_QUESTION_REREAD:
        return plan_value_list_equal(a->reread, b->reread);
    case CORE_DATA_QUESTION_REJECTED:
        return plan_value_list_equal(a->rejected.args, b->rejected.args) && core_data_failure_equal(&a->rejected.cause, &b->rejected.cause);
    case CORE_DATA_QUESTION_ASK:
        return plan_value_list_equal(a->ask.args, b->ask.args) && core_data_work_equal(&a->ask.work, &b->ask.work) && shared_taken_option_equal(a->ask.taken, b->ask.taken);
    default:
        return true;
    }
}
int core_data_question_compare(const struct core_data_question *a, const struct core_data_question *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_DATA_QUESTION_SAMPLE: {
        return plan_value_compare(&a->sample, &b->sample);
    }
    case CORE_DATA_QUESTION_BAKED: {
        int order = plan_value_list_compare(a->baked.args, b->baked.args);
        return order ? order : plan_value_compare(&a->baked.value, &b->baked.value);
    }
    case CORE_DATA_QUESTION_FAMILY: {
        return list_change_compare(&a->family, &b->family);
    }
    case CORE_DATA_QUESTION_PAGES: {
        return list_change_compare(&a->pages, &b->pages);
    }
    case CORE_DATA_QUESTION_UNMOUNT: {
        return plan_value_compare(&a->unmount, &b->unmount);
    }
    case CORE_DATA_QUESTION_REUSE: {
        return plan_value_list_compare(a->reuse.args, b->reuse.args);
    }
    case CORE_DATA_QUESTION_REREAD: {
        return plan_value_list_compare(a->reread, b->reread);
    }
    case CORE_DATA_QUESTION_REJECTED: {
        int order = plan_value_list_compare(a->rejected.args, b->rejected.args);
        return order ? order : core_data_failure_compare(&a->rejected.cause, &b->rejected.cause);
    }
    case CORE_DATA_QUESTION_ASK: {
        int order = plan_value_list_compare(a->ask.args, b->ask.args);
        if (!order) order = core_data_work_compare(&a->ask.work, &b->ask.work);
        return order ? order : shared_taken_option_compare(a->ask.taken, b->ask.taken);
    }
    default:
        return 0;
    }
}
struct events events_clone(const struct events *x) {
    struct events copy = *x;
    copy.released = u64_list_clone(copy.released);
    copy.cancelled = u64_list_clone(copy.cancelled);
    return copy;
}
bool events_equal(const struct events *a, const struct events *b) {
    return u64_list_equal(a->released, b->released) && u64_list_equal(a->cancelled, b->cancelled);
}
int events_compare(const struct events *a, const struct events *b) {
    int order = u64_list_compare(a->released, b->released);
    return order ? order : u64_list_compare(a->cancelled, b->cancelled);
}
struct core_data_viewport_sample core_data_viewport_sample_clone(const struct core_data_viewport_sample *x) {
    return *x;
}
bool core_data_viewport_sample_equal(const struct core_data_viewport_sample *a, const struct core_data_viewport_sample *b) {
    return f32_x2_equal(&a->points, &b->points) && f32_x4_equal(&a->safe_area, &b->safe_area) && a->keyboard_height == b->keyboard_height && a->preferences == b->preferences && env_viewport_fold_equal(&a->fold, &b->fold) && bool_option_equal(a->ios_accessibility_text_size, b->ios_accessibility_text_size);
}
int core_data_viewport_sample_compare(const struct core_data_viewport_sample *a, const struct core_data_viewport_sample *b) {
    int order = f32_x2_compare(&a->points, &b->points);
    if (!order) order = f32_x4_compare(&a->safe_area, &b->safe_area);
    if (!order) order = (a->keyboard_height > b->keyboard_height) - (a->keyboard_height < b->keyboard_height);
    if (!order) order = (a->preferences > b->preferences) - (a->preferences < b->preferences);
    if (!order) order = env_viewport_fold_compare(&a->fold, &b->fold);
    return order ? order : bool_option_compare(a->ios_accessibility_text_size, b->ios_accessibility_text_size);
}
struct core_data_samples_core_data_viewport_sample_callback core_data_samples_core_data_viewport_sample_callback_clone(const struct core_data_samples_core_data_viewport_sample_callback *x) {
    struct core_data_samples_core_data_viewport_sample_callback copy = *x;
    copy.rows = size_list_clone(copy.rows);
    return copy;
}
bool core_data_samples_core_data_viewport_sample_callback_equal(const struct core_data_samples_core_data_viewport_sample_callback *a, const struct core_data_samples_core_data_viewport_sample_callback *b) {
    return size_list_equal(a->rows, b->rows) && core_data_viewport_sample_equal(&a->sample, &b->sample) && a->project == b->project;
}
int core_data_samples_core_data_viewport_sample_callback_compare(const struct core_data_samples_core_data_viewport_sample_callback *a, const struct core_data_samples_core_data_viewport_sample_callback *b) {
    int order = size_list_compare(a->rows, b->rows);
    if (!order) order = core_data_viewport_sample_compare(&a->sample, &b->sample);
    return order ? order : 0;
}
struct core_data_terminal_surface_sample core_data_terminal_surface_sample_clone(const struct core_data_terminal_surface_sample *x) {
    return *x;
}
bool core_data_terminal_surface_sample_equal(const struct core_data_terminal_surface_sample *a, const struct core_data_terminal_surface_sample *b) {
    return slice_equal(a->mode, b->mode) && slice_equal(a->images, b->images) && a->colors == b->colors && a->log == b->log && slice_equal(a->printed, b->printed) && a->seq == b->seq;
}
int core_data_terminal_surface_sample_compare(const struct core_data_terminal_surface_sample *a, const struct core_data_terminal_surface_sample *b) {
    int order = slice_compare(a->mode, b->mode);
    if (!order) order = slice_compare(a->images, b->images);
    if (!order) order = (a->colors > b->colors) - (a->colors < b->colors);
    if (!order) order = (a->log > b->log) - (a->log < b->log);
    if (!order) order = slice_compare(a->printed, b->printed);
    return order ? order : (a->seq > b->seq) - (a->seq < b->seq);
}
struct core_data_samples_core_data_terminal_surface_sample_callback core_data_samples_core_data_terminal_surface_sample_callback_clone(const struct core_data_samples_core_data_terminal_surface_sample_callback *x) {
    struct core_data_samples_core_data_terminal_surface_sample_callback copy = *x;
    copy.rows = size_list_clone(copy.rows);
    return copy;
}
bool core_data_samples_core_data_terminal_surface_sample_callback_equal(const struct core_data_samples_core_data_terminal_surface_sample_callback *a, const struct core_data_samples_core_data_terminal_surface_sample_callback *b) {
    return size_list_equal(a->rows, b->rows) && core_data_terminal_surface_sample_equal(&a->sample, &b->sample) && a->project == b->project;
}
int core_data_samples_core_data_terminal_surface_sample_callback_compare(const struct core_data_samples_core_data_terminal_surface_sample_callback *a, const struct core_data_samples_core_data_terminal_surface_sample_callback *b) {
    int order = size_list_compare(a->rows, b->rows);
    if (!order) order = core_data_terminal_surface_sample_compare(&a->sample, &b->sample);
    return order ? order : 0;
}
struct core_data_samples_host_facts_callback core_data_samples_host_facts_callback_clone(const struct core_data_samples_host_facts_callback *x) {
    struct core_data_samples_host_facts_callback copy = *x;
    copy.rows = size_list_clone(copy.rows);
    copy.sample = host_facts_clone(&copy.sample);
    return copy;
}
bool core_data_samples_host_facts_callback_equal(const struct core_data_samples_host_facts_callback *a, const struct core_data_samples_host_facts_callback *b) {
    return size_list_equal(a->rows, b->rows) && host_facts_equal(&a->sample, &b->sample) && a->project == b->project;
}
int core_data_samples_host_facts_callback_compare(const struct core_data_samples_host_facts_callback *a, const struct core_data_samples_host_facts_callback *b) {
    int order = size_list_compare(a->rows, b->rows);
    if (!order) order = host_facts_compare(&a->sample, &b->sample);
    return order ? order : 0;
}
struct members_writes members_writes_clone(const struct members_writes *x) {
    struct members_writes copy = *x;
    copy.value = size_slice_list_map_x1_clone(&copy.value);
    return copy;
}
bool members_writes_equal(const struct members_writes *a, const struct members_writes *b) {
    return size_slice_list_map_x1_equal(&a->value, &b->value);
}
int members_writes_compare(const struct members_writes *a, const struct members_writes *b) {
    return size_slice_list_map_x1_compare(&a->value, &b->value);
}
struct timeouts_limit_list timeouts_limit_list_clone(struct timeouts_limit_list x) {
    struct timeouts_limit_list copy = COPY(x);
    return copy;
}
bool timeouts_limit_list_equal(struct timeouts_limit_list a, struct timeouts_limit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(timeouts_limit_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int timeouts_limit_list_compare(struct timeouts_limit_list a, struct timeouts_limit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = timeouts_limit_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct timeouts_limits timeouts_limits_clone(const struct timeouts_limits *x) {
    struct timeouts_limits copy = *x;
    copy.value = timeouts_limit_list_clone(copy.value);
    return copy;
}
bool timeouts_limits_equal(const struct timeouts_limits *a, const struct timeouts_limits *b) {
    return timeouts_limit_list_equal(a->value, b->value);
}
int timeouts_limits_compare(const struct timeouts_limits *a, const struct timeouts_limits *b) {
    return timeouts_limit_list_compare(a->value, b->value);
}
struct issued_list issued_list_clone(struct issued_list x) {
    struct issued_list copy = COPY(x);
    EACH (item, copy) *item = issued_clone(item);
    return copy;
}
bool issued_list_equal(struct issued_list a, struct issued_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(issued_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int issued_list_compare(struct issued_list a, struct issued_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = issued_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct issued_http_list issued_http_list_clone(struct issued_http_list x) {
    struct issued_http_list copy = COPY(x);
    EACH (item, copy) *item = issued_http_clone(item);
    return copy;
}
bool issued_http_list_equal(struct issued_http_list a, struct issued_http_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(issued_http_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int issued_http_list_compare(struct issued_http_list a, struct issued_http_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = issued_http_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_core_data_capability_core_data_target_pair_map u64_core_data_capability_core_data_target_pair_map_clone(struct u64_core_data_capability_core_data_target_pair_map x) {
    struct u64_core_data_capability_core_data_target_pair_map copy = COPY(x);
    return copy;
}
bool u64_core_data_capability_core_data_target_pair_map_equal(struct u64_core_data_capability_core_data_target_pair_map a, struct u64_core_data_capability_core_data_target_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && core_data_capability_core_data_target_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_core_data_capability_core_data_target_pair_map_compare(struct u64_core_data_capability_core_data_target_pair_map a, struct u64_core_data_capability_core_data_target_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = core_data_capability_core_data_target_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_data_target_u64_core_data_failure_triple_list core_data_target_u64_core_data_failure_triple_list_clone(struct core_data_target_u64_core_data_failure_triple_list x) {
    struct core_data_target_u64_core_data_failure_triple_list copy = COPY(x);
    EACH (item, copy) *item = core_data_target_u64_core_data_failure_triple_clone(item);
    return copy;
}
bool core_data_target_u64_core_data_failure_triple_list_equal(struct core_data_target_u64_core_data_failure_triple_list a, struct core_data_target_u64_core_data_failure_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_data_target_u64_core_data_failure_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_data_target_u64_core_data_failure_triple_list_compare(struct core_data_target_u64_core_data_failure_triple_list a, struct core_data_target_u64_core_data_failure_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_data_target_u64_core_data_failure_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mutation_list mutation_list_clone(struct mutation_list x) {
    struct mutation_list copy = COPY(x);
    EACH (item, copy) *item = mutation_clone(item);
    return copy;
}
bool mutation_list_equal(struct mutation_list a, struct mutation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(mutation_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int mutation_list_compare(struct mutation_list a, struct mutation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = mutation_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_due_pair_option_list u64_due_pair_option_list_clone(struct u64_due_pair_option_list x) {
    struct u64_due_pair_option_list copy = COPY(x);
    return copy;
}
bool u64_due_pair_option_list_equal(struct u64_due_pair_option_list a, struct u64_due_pair_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_due_pair_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_due_pair_option_list_compare(struct u64_due_pair_option_list a, struct u64_due_pair_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_due_pair_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct due_deadlines due_deadlines_clone(const struct due_deadlines *x) {
    struct due_deadlines copy = *x;
    copy.tree = u64_due_pair_option_list_clone(copy.tree);
    return copy;
}
bool due_deadlines_equal(const struct due_deadlines *a, const struct due_deadlines *b) {
    return u64_due_pair_option_list_equal(a->tree, b->tree);
}
int due_deadlines_compare(const struct due_deadlines *a, const struct due_deadlines *b) {
    return u64_due_pair_option_list_compare(a->tree, b->tree);
}
struct fetch_link_option fetch_link_option_clone(struct fetch_link_option x) {
    return x;
}
bool fetch_link_option_equal(struct fetch_link_option a, struct fetch_link_option b) {
    return a.some == b.some && (!a.some || fetch_link_equal(&a.value, &b.value));
}
int fetch_link_option_compare(struct fetch_link_option a, struct fetch_link_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fetch_link_compare(&a.value, &b.value);
}
struct data data_clone(const struct data *x) {
    struct data copy = *x;
    copy.writes = members_writes_clone(&copy.writes);
    copy.observers = observers_clone(&copy.observers);
    copy.resources = resource_list_clone(copy.resources);
    copy.viewport = copy.viewport ? BOX(core_data_samples_core_data_viewport_sample_callback_clone(copy.viewport)) : nullptr;
    copy.terminal_surface = copy.terminal_surface ? BOX(core_data_samples_core_data_terminal_surface_sample_callback_clone(copy.terminal_surface)) : nullptr;
    copy.host_facts = copy.host_facts ? BOX(core_data_samples_host_facts_callback_clone(copy.host_facts)) : nullptr;
    copy.polls = copy.polls ? BOX(polls_samples_clone(copy.polls)) : nullptr;
    copy.feeds = feeds_clone(&copy.feeds);
    copy.limits = timeouts_limits_clone(&copy.limits);
    copy.failure_readers = size_list_clone(copy.failure_readers);
    copy.mutation_by_slot = u32_size_map_clone(copy.mutation_by_slot);
    copy.derive_cells = size_size_size_pair_map_option_clone(copy.derive_cells);
    copy.issued = issued_list_clone(copy.issued);
    copy.http = issued_http_list_clone(copy.http);
    copy.cancelled = u64_list_clone(copy.cancelled);
    copy.retired = retired_clone(&copy.retired);
    copy.live = u64_core_data_capability_core_data_target_pair_map_clone(copy.live);
    copy.pending_failures = core_data_target_u64_core_data_failure_triple_list_clone(copy.pending_failures);
    copy.events = events_clone(&copy.events);
    copy.mutations = mutation_list_clone(copy.mutations);
    copy.due = due_deadlines_clone(&copy.due);
    copy.refresh_writers = size_list_clone(copy.refresh_writers);
    copy.fetch_by_source = u32_size_map_clone(copy.fetch_by_source);
    copy.account = copy.account ? BOX(account_state_clone(copy.account)) : nullptr;
    return copy;
}
bool data_equal(const struct data *a, const struct data *b) {
    return members_writes_equal(&a->writes, &b->writes) && observers_equal(&a->observers, &b->observers) && resource_list_equal(a->resources, b->resources) && (a->viewport == b->viewport || (a->viewport && b->viewport && core_data_samples_core_data_viewport_sample_callback_equal(a->viewport, b->viewport))) && (a->terminal_surface == b->terminal_surface || (a->terminal_surface && b->terminal_surface && core_data_samples_core_data_terminal_surface_sample_callback_equal(a->terminal_surface, b->terminal_surface))) && (a->host_facts == b->host_facts || (a->host_facts && b->host_facts && core_data_samples_host_facts_callback_equal(a->host_facts, b->host_facts))) && (a->polls == b->polls || (a->polls && b->polls && polls_samples_equal(a->polls, b->polls))) && feeds_equal(&a->feeds, &b->feeds) && timeouts_limits_equal(&a->limits, &b->limits) && a->local_slots == b->local_slots && size_list_equal(a->failure_readers, b->failure_readers) && u32_size_map_equal(a->mutation_by_slot, b->mutation_by_slot) && a->next == b->next && a->member_rows == b->member_rows && size_size_size_pair_map_option_equal(a->derive_cells, b->derive_cells) && issued_list_equal(a->issued, b->issued) && issued_http_list_equal(a->http, b->http) && u64_list_equal(a->cancelled, b->cancelled) && retired_equal(&a->retired, &b->retired) && u64_core_data_capability_core_data_target_pair_map_equal(a->live, b->live) && core_data_target_u64_core_data_failure_triple_list_equal(a->pending_failures, b->pending_failures) && events_equal(&a->events, &b->events) && mutation_list_equal(a->mutations, b->mutations) && due_deadlines_equal(&a->due, &b->due) && a->sent == b->sent && size_list_equal(a->refresh_writers, b->refresh_writers) && u32_size_map_equal(a->fetch_by_source, b->fetch_by_source) && fetch_link_option_equal(a->fetch_link, b->fetch_link) && (a->account == b->account || (a->account && b->account && account_state_equal(a->account, b->account))) && a->since == b->since && a->heard == b->heard;
}
int data_compare(const struct data *a, const struct data *b) {
    int order = members_writes_compare(&a->writes, &b->writes);
    if (!order) order = observers_compare(&a->observers, &b->observers);
    if (!order) order = resource_list_compare(a->resources, b->resources);
    if (!order) order = (!a->viewport || !b->viewport ? !!a->viewport - !!b->viewport : core_data_samples_core_data_viewport_sample_callback_compare(a->viewport, b->viewport));
    if (!order) order = (!a->terminal_surface || !b->terminal_surface ? !!a->terminal_surface - !!b->terminal_surface : core_data_samples_core_data_terminal_surface_sample_callback_compare(a->terminal_surface, b->terminal_surface));
    if (!order) order = (!a->host_facts || !b->host_facts ? !!a->host_facts - !!b->host_facts : core_data_samples_host_facts_callback_compare(a->host_facts, b->host_facts));
    if (!order) order = (!a->polls || !b->polls ? !!a->polls - !!b->polls : polls_samples_compare(a->polls, b->polls));
    if (!order) order = feeds_compare(&a->feeds, &b->feeds);
    if (!order) order = timeouts_limits_compare(&a->limits, &b->limits);
    if (!order) order = (a->local_slots > b->local_slots) - (a->local_slots < b->local_slots);
    if (!order) order = size_list_compare(a->failure_readers, b->failure_readers);
    if (!order) order = u32_size_map_compare(a->mutation_by_slot, b->mutation_by_slot);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = (a->member_rows > b->member_rows) - (a->member_rows < b->member_rows);
    if (!order) order = size_size_size_pair_map_option_compare(a->derive_cells, b->derive_cells);
    if (!order) order = issued_list_compare(a->issued, b->issued);
    if (!order) order = issued_http_list_compare(a->http, b->http);
    if (!order) order = u64_list_compare(a->cancelled, b->cancelled);
    if (!order) order = retired_compare(&a->retired, &b->retired);
    if (!order) order = u64_core_data_capability_core_data_target_pair_map_compare(a->live, b->live);
    if (!order) order = core_data_target_u64_core_data_failure_triple_list_compare(a->pending_failures, b->pending_failures);
    if (!order) order = events_compare(&a->events, &b->events);
    if (!order) order = mutation_list_compare(a->mutations, b->mutations);
    if (!order) order = due_deadlines_compare(&a->due, &b->due);
    if (!order) order = (a->sent > b->sent) - (a->sent < b->sent);
    if (!order) order = size_list_compare(a->refresh_writers, b->refresh_writers);
    if (!order) order = u32_size_map_compare(a->fetch_by_source, b->fetch_by_source);
    if (!order) order = fetch_link_option_compare(a->fetch_link, b->fetch_link);
    if (!order) order = (!a->account || !b->account ? !!a->account - !!b->account : account_state_compare(a->account, b->account));
    if (!order) order = (a->since > b->since) - (a->since < b->since);
    return order ? order : (a->heard > b->heard) - (a->heard < b->heard);
}
struct data data_default(void) {
    return (struct data){.writes = members_writes_default(), .observers = observers_default()};
}
struct account_state account_state_clone(const struct account_state *x) {
    struct account_state copy = *x;
    copy.cached = plan_value_option_clone(copy.cached);
    return copy;
}
bool account_state_equal(const struct account_state *a, const struct account_state *b) {
    return slice_equal(a->seal, b->seal) && plan_value_option_equal(a->cached, b->cached);
}
int account_state_compare(const struct account_state *a, const struct account_state *b) {
    int order = slice_compare(a->seal, b->seal);
    return order ? order : plan_value_option_compare(a->cached, b->cached);
}
struct core_data_capability_core_data_work_pair_list core_data_capability_core_data_work_pair_list_clone(struct core_data_capability_core_data_work_pair_list x) {
    struct core_data_capability_core_data_work_pair_list copy = COPY(x);
    EACH (item, copy) *item = core_data_capability_core_data_work_pair_clone(item);
    return copy;
}
bool core_data_capability_core_data_work_pair_list_equal(struct core_data_capability_core_data_work_pair_list a, struct core_data_capability_core_data_work_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_data_capability_core_data_work_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_data_capability_core_data_work_pair_list_compare(struct core_data_capability_core_data_work_pair_list a, struct core_data_capability_core_data_work_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_data_capability_core_data_work_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct prepared_question prepared_question_clone(const struct prepared_question *x) {
    struct prepared_question copy = *x;
    copy.question = core_data_question_clone(&copy.question);
    copy.http = http_request_option_clone(copy.http);
    copy.early = core_data_capability_core_data_work_pair_list_clone(copy.early);
    return copy;
}
bool prepared_question_equal(const struct prepared_question *a, const struct prepared_question *b) {
    return a->index == b->index && core_data_question_equal(&a->question, &b->question) && core_data_capability_option_equal(a->cap, b->cap) && http_request_option_equal(a->http, b->http) && core_data_capability_core_data_work_pair_list_equal(a->early, b->early);
}
int prepared_question_compare(const struct prepared_question *a, const struct prepared_question *b) {
    int order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = core_data_question_compare(&a->question, &b->question);
    if (!order) order = core_data_capability_option_compare(a->cap, b->cap);
    if (!order) order = http_request_option_compare(a->http, b->http);
    return order ? order : core_data_capability_core_data_work_pair_list_compare(a->early, b->early);
}
struct prepared_question_list prepared_question_list_clone(struct prepared_question_list x) {
    struct prepared_question_list copy = COPY(x);
    EACH (item, copy) *item = prepared_question_clone(item);
    return copy;
}
bool prepared_question_list_equal(struct prepared_question_list a, struct prepared_question_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(prepared_question_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int prepared_question_list_compare(struct prepared_question_list a, struct prepared_question_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = prepared_question_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_data_capability_core_data_target_core_data_work_triple_list core_data_capability_core_data_target_core_data_work_triple_list_clone(struct core_data_capability_core_data_target_core_data_work_triple_list x) {
    struct core_data_capability_core_data_target_core_data_work_triple_list copy = COPY(x);
    EACH (item, copy) *item = core_data_capability_core_data_target_core_data_work_triple_clone(item);
    return copy;
}
bool core_data_capability_core_data_target_core_data_work_triple_list_equal(struct core_data_capability_core_data_target_core_data_work_triple_list a, struct core_data_capability_core_data_target_core_data_work_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_data_capability_core_data_target_core_data_work_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_data_capability_core_data_target_core_data_work_triple_list_compare(struct core_data_capability_core_data_target_core_data_work_triple_list a, struct core_data_capability_core_data_target_core_data_work_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_data_capability_core_data_target_core_data_work_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_mutation_map size_mutation_map_clone(struct size_mutation_map x) {
    struct size_mutation_map copy = COPY(x);
    EACH (item, copy) {
        item->value = mutation_clone(&item->value);
    }
    return copy;
}
bool size_mutation_map_equal(struct size_mutation_map a, struct size_mutation_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && mutation_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_mutation_map_compare(struct size_mutation_map a, struct size_mutation_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = mutation_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_data_prepared core_data_prepared_clone(const struct core_data_prepared *x) {
    struct core_data_prepared copy = *x;
    copy.lists = size_any_pair_list_clone(copy.lists);
    copy.changes = prepared_question_list_clone(copy.changes);
    copy.sample_args = plan_value_list_option_clone(copy.sample_args);
    copy.cancelled = u64_list_clone(copy.cancelled);
    copy.sends = core_data_capability_core_data_target_core_data_work_triple_list_clone(copy.sends);
    copy.mutations = size_mutation_map_clone(copy.mutations);
    copy.refresh_writers = size_size_map_clone(copy.refresh_writers);
    return copy;
}
bool core_data_prepared_equal(const struct core_data_prepared *a, const struct core_data_prepared *b) {
    return size_any_pair_list_equal(a->lists, b->lists) && prepared_question_list_equal(a->changes, b->changes) && plan_value_list_option_equal(a->sample_args, b->sample_args) && u64_list_equal(a->cancelled, b->cancelled) && a->next == b->next && a->member_rows == b->member_rows && a->sent == b->sent && core_data_capability_core_data_target_core_data_work_triple_list_equal(a->sends, b->sends) && size_mutation_map_equal(a->mutations, b->mutations) && size_size_map_equal(a->refresh_writers, b->refresh_writers) && bool_option_equal(a->write_settled, b->write_settled);
}
int core_data_prepared_compare(const struct core_data_prepared *a, const struct core_data_prepared *b) {
    int order = size_any_pair_list_compare(a->lists, b->lists);
    if (!order) order = prepared_question_list_compare(a->changes, b->changes);
    if (!order) order = plan_value_list_option_compare(a->sample_args, b->sample_args);
    if (!order) order = u64_list_compare(a->cancelled, b->cancelled);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = (a->member_rows > b->member_rows) - (a->member_rows < b->member_rows);
    if (!order) order = (a->sent > b->sent) - (a->sent < b->sent);
    if (!order) order = core_data_capability_core_data_target_core_data_work_triple_list_compare(a->sends, b->sends);
    if (!order) order = size_mutation_map_compare(a->mutations, b->mutations);
    if (!order) order = size_size_map_compare(a->refresh_writers, b->refresh_writers);
    return order ? order : bool_option_compare(a->write_settled, b->write_settled);
}
struct member_key member_key_clone(const struct member_key *x) {
    return *x;
}
bool member_key_equal(const struct member_key *a, const struct member_key *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MEMBER_KEY_NUMBER:
        return a->number == b->number;
    case MEMBER_KEY_BOOL:
        return a->bool_ == b->bool_;
    case MEMBER_KEY_SHORT:
        return a->short_.first == b->short_.first && u8_x14_equal(&a->short_.second, &b->short_.second);
    case MEMBER_KEY_LONG:
        return slice_equal(a->long_, b->long_);
    default:
        return true;
    }
}
int member_key_compare(const struct member_key *a, const struct member_key *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MEMBER_KEY_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case MEMBER_KEY_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case MEMBER_KEY_SHORT: {
        int order = (a->short_.first > b->short_.first) - (a->short_.first < b->short_.first);
        return order ? order : u8_x14_compare(&a->short_.second, &b->short_.second);
    }
    case MEMBER_KEY_LONG: {
        return slice_compare(a->long_, b->long_);
    }
    default:
        return 0;
    }
}
struct members_positions members_positions_clone(const struct members_positions *x) {
    struct members_positions copy = *x;
    switch (copy.kind) {
    case MEMBERS_POSITIONS_MANY:
        copy.many = copy.many ? BOX(size_list_clone(*copy.many)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool members_positions_equal(const struct members_positions *a, const struct members_positions *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MEMBERS_POSITIONS_ONE:
        return a->one == b->one;
    case MEMBERS_POSITIONS_MANY:
        return (a->many == b->many || (a->many && b->many && size_list_equal((*a->many), (*b->many))));
    default:
        return true;
    }
}
int members_positions_compare(const struct members_positions *a, const struct members_positions *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MEMBERS_POSITIONS_ONE: {
        return (a->one > b->one) - (a->one < b->one);
    }
    case MEMBERS_POSITIONS_MANY: {
        return (!a->many || !b->many ? !!a->many - !!b->many : size_list_compare((*a->many), (*b->many)));
    }
    default:
        return 0;
    }
}
struct member_shared_list member_shared_list_clone(struct member_shared_list x) {
    struct member_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool member_shared_list_equal(struct member_shared_list a, struct member_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && member_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int member_shared_list_compare(struct member_shared_list a, struct member_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : member_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_core_data_failure_map size_core_data_failure_map_clone(struct size_core_data_failure_map x) {
    struct size_core_data_failure_map copy = COPY(x);
    EACH (item, copy) {
        item->value = core_data_failure_clone(&item->value);
    }
    return copy;
}
bool size_core_data_failure_map_equal(struct size_core_data_failure_map a, struct size_core_data_failure_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && core_data_failure_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_core_data_failure_map_compare(struct size_core_data_failure_map a, struct size_core_data_failure_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = core_data_failure_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct members_live members_live_clone(const struct members_live *x) {
    struct members_live copy = *x;
    copy.join_reads = SHARE(copy.join_reads);
    copy.order = SHARE(copy.order);
    copy.keys = SHARE(copy.keys);
    copy.by_id = member_shared_list_clone(copy.by_id);
    copy.positions = SHARE(copy.positions);
    copy.ordinals = SHARE(copy.ordinals);
    copy.failed = size_core_data_failure_map_clone(copy.failed);
    copy.aggregate = plan_value_option_clone(copy.aggregate);
    copy.previous = plan_value_option_clone(copy.previous);
    return copy;
}
bool members_live_equal(const struct members_live *a, const struct members_live *b) {
    return (a->join_reads == b->join_reads || (a->join_reads && b->join_reads && size_set_equal((*a->join_reads), (*b->join_reads)))) && (a->order == b->order || (a->order && b->order && size_list_equal((*a->order), (*b->order)))) && (a->keys == b->keys || (a->keys && b->keys && member_key_size_map_equal((*a->keys), (*b->keys)))) && member_shared_list_equal(a->by_id, b->by_id) && (a->positions == b->positions || (a->positions && b->positions && members_positions_list_equal((*a->positions), (*b->positions)))) && (a->ordinals == b->ordinals || (a->ordinals && b->ordinals && size_list_equal((*a->ordinals), (*b->ordinals)))) && a->pending == b->pending && a->stale == b->stale && size_core_data_failure_map_equal(a->failed, b->failed) && plan_value_option_equal(a->aggregate, b->aggregate) && plan_value_option_equal(a->previous, b->previous);
}
int members_live_compare(const struct members_live *a, const struct members_live *b) {
    int order = (!a->join_reads || !b->join_reads ? !!a->join_reads - !!b->join_reads : size_set_compare((*a->join_reads), (*b->join_reads)));
    if (!order) order = (!a->order || !b->order ? !!a->order - !!b->order : size_list_compare((*a->order), (*b->order)));
    if (!order) order = (!a->keys || !b->keys ? !!a->keys - !!b->keys : member_key_size_map_compare((*a->keys), (*b->keys)));
    if (!order) order = member_shared_list_compare(a->by_id, b->by_id);
    if (!order) order = (!a->positions || !b->positions ? !!a->positions - !!b->positions : members_positions_list_compare((*a->positions), (*b->positions)));
    if (!order) order = (!a->ordinals || !b->ordinals ? !!a->ordinals - !!b->ordinals : size_list_compare((*a->ordinals), (*b->ordinals)));
    if (!order) order = (a->pending > b->pending) - (a->pending < b->pending);
    if (!order) order = (a->stale > b->stale) - (a->stale < b->stale);
    if (!order) order = size_core_data_failure_map_compare(a->failed, b->failed);
    if (!order) order = plan_value_option_compare(a->aggregate, b->aggregate);
    return order ? order : plan_value_option_compare(a->previous, b->previous);
}
struct members_live members_live_default(void) {
    return (struct members_live){.join_reads = BOX((struct size_set){}), .order = BOX((struct size_list){}), .keys = BOX((struct member_key_size_map){}), .positions = BOX((struct members_positions_list){}), .ordinals = BOX((struct size_list){})};
}
struct family family_clone(const struct family *x) {
    struct family copy = *x;
    copy.list = core_eval_step_list_clone(copy.list);
    copy.key = core_eval_step_list_clone(copy.key);
    copy.initial = plan_value_clone(&copy.initial);
    copy.live = members_live_clone(&copy.live);
    return copy;
}
bool family_equal(const struct family *a, const struct family *b) {
    return a->dependent_join == b->dependent_join && a->visit_inputs == b->visit_inputs && core_eval_step_list_equal(a->list, b->list) && core_eval_step_list_equal(a->key, b->key) && plan_value_equal(&a->initial, &b->initial) && members_live_equal(&a->live, &b->live);
}
int family_compare(const struct family *a, const struct family *b) {
    int order = (a->dependent_join > b->dependent_join) - (a->dependent_join < b->dependent_join);
    if (!order) order = (a->visit_inputs > b->visit_inputs) - (a->visit_inputs < b->visit_inputs);
    if (!order) order = core_eval_step_list_compare(a->list, b->list);
    if (!order) order = core_eval_step_list_compare(a->key, b->key);
    if (!order) order = plan_value_compare(&a->initial, &b->initial);
    return order ? order : members_live_compare(&a->live, &b->live);
}
struct core_data_failure_option core_data_failure_option_clone(struct core_data_failure_option x) {
    struct core_data_failure_option copy = x;
    if (copy.some) copy.value = core_data_failure_clone(&copy.value);
    return copy;
}
bool core_data_failure_option_equal(struct core_data_failure_option a, struct core_data_failure_option b) {
    return a.some == b.some && (!a.some || core_data_failure_equal(&a.value, &b.value));
}
int core_data_failure_option_compare(struct core_data_failure_option a, struct core_data_failure_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_data_failure_compare(&a.value, &b.value);
}
struct member member_clone(const struct member *x) {
    struct member copy = *x;
    copy.asked = core_data_asked_clone(&copy.asked);
    copy.value = plan_value_clone(&copy.value);
    copy.failure = core_data_failure_option_clone(copy.failure);
    return copy;
}
bool member_equal(const struct member *a, const struct member *b) {
    return core_data_asked_equal(&a->asked, &b->asked) && plan_value_equal(&a->value, &b->value) && core_data_failure_option_equal(a->failure, b->failure);
}
int member_compare(const struct member *a, const struct member *b) {
    int order = core_data_asked_compare(&a->asked, &b->asked);
    if (!order) order = plan_value_compare(&a->value, &b->value);
    return order ? order : core_data_failure_option_compare(a->failure, b->failure);
}
struct size_core_data_work_pair_list size_core_data_work_pair_list_clone(struct size_core_data_work_pair_list x) {
    struct size_core_data_work_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_core_data_work_pair_clone(item);
    return copy;
}
bool size_core_data_work_pair_list_equal(struct size_core_data_work_pair_list a, struct size_core_data_work_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_core_data_work_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_core_data_work_pair_list_compare(struct size_core_data_work_pair_list a, struct size_core_data_work_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_core_data_work_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_data_capability_list core_data_capability_list_clone(struct core_data_capability_list x) {
    struct core_data_capability_list copy = COPY(x);
    return copy;
}
bool core_data_capability_list_equal(struct core_data_capability_list a, struct core_data_capability_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_data_capability_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_data_capability_list_compare(struct core_data_capability_list a, struct core_data_capability_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_data_capability_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct members_edit members_edit_clone(const struct members_edit *x) {
    struct members_edit copy = *x;
    copy.live = members_live_clone(&copy.live);
    copy.issue = size_core_data_work_pair_list_clone(copy.issue);
    copy.cancel = core_data_capability_list_clone(copy.cancel);
    return copy;
}
bool members_edit_equal(const struct members_edit *a, const struct members_edit *b) {
    return members_live_equal(&a->live, &b->live) && size_core_data_work_pair_list_equal(a->issue, b->issue) && core_data_capability_list_equal(a->cancel, b->cancel);
}
int members_edit_compare(const struct members_edit *a, const struct members_edit *b) {
    int order = members_live_compare(&a->live, &b->live);
    if (!order) order = size_core_data_work_pair_list_compare(a->issue, b->issue);
    return order ? order : core_data_capability_list_compare(a->cancel, b->cancel);
}
struct size_members_update_map size_members_update_map_clone(struct size_members_update_map x) {
    struct size_members_update_map copy = COPY(x);
    EACH (item, copy) {
        item->value = members_update_clone(&item->value);
    }
    return copy;
}
bool size_members_update_map_equal(struct size_members_update_map a, struct size_members_update_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && members_update_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_members_update_map_compare(struct size_members_update_map a, struct size_members_update_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = members_update_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct land land_clone(const struct land *x) {
    struct land copy = *x;
    copy.updates = size_members_update_map_clone(copy.updates);
    copy.projection = plan_value_option_clone(copy.projection);
    return copy;
}
bool land_equal(const struct land *a, const struct land *b) {
    return size_members_update_map_equal(a->updates, b->updates) && a->pending == b->pending && a->stale == b->stale && a->failed == b->failed && a->changed == b->changed && plan_value_option_equal(a->projection, b->projection);
}
int land_compare(const struct land *a, const struct land *b) {
    int order = size_members_update_map_compare(a->updates, b->updates);
    if (!order) order = (a->pending > b->pending) - (a->pending < b->pending);
    if (!order) order = (a->stale > b->stale) - (a->stale < b->stale);
    if (!order) order = (a->failed > b->failed) - (a->failed < b->failed);
    if (!order) order = (a->changed > b->changed) - (a->changed < b->changed);
    return order ? order : plan_value_option_compare(a->projection, b->projection);
}
struct members_update members_update_clone(const struct members_update *x) {
    struct members_update copy = *x;
    copy.value = plan_value_option_clone(copy.value);
    copy.failure = core_data_failure_option_clone(copy.failure);
    return copy;
}
bool members_update_equal(const struct members_update *a, const struct members_update *b) {
    return plan_value_option_equal(a->value, b->value) && core_data_failure_option_equal(a->failure, b->failure) && a->answered == b->answered && core_data_capability_option_equal(a->next, b->next);
}
int members_update_compare(const struct members_update *a, const struct members_update *b) {
    int order = plan_value_option_compare(a->value, b->value);
    if (!order) order = core_data_failure_option_compare(a->failure, b->failure);
    if (!order) order = (a->answered > b->answered) - (a->answered < b->answered);
    return order ? order : core_data_capability_option_compare(a->next, b->next);
}
struct parameters parameters_clone(const struct parameters *x) {
    struct parameters copy = *x;
    copy.second = plan_value_list_clone(copy.second);
    return copy;
}
bool parameters_equal(const struct parameters *a, const struct parameters *b) {
    return a->first == b->first && plan_value_list_equal(a->second, b->second);
}
int parameters_compare(const struct parameters *a, const struct parameters *b) {
    int order = 0;
    return order ? order : plan_value_list_compare(a->second, b->second);
}
struct sweeps_row sweeps_row_clone(struct sweeps_row x) {
    return x;
}
bool sweeps_row_equal(struct sweeps_row a, struct sweeps_row b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SWEEPS_ROW_DERIVE:
        return a.derive == b.derive;
    case SWEEPS_ROW_RESOURCE:
        return a.resource == b.resource;
    default:
        return true;
    }
}
int sweeps_row_compare(struct sweeps_row a, struct sweeps_row b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SWEEPS_ROW_DERIVE: {
        return (a.derive > b.derive) - (a.derive < b.derive);
    }
    case SWEEPS_ROW_RESOURCE: {
        return (a.resource > b.resource) - (a.resource < b.resource);
    }
    default:
        return 0;
    }
}
struct send send_clone(const struct send *x) {
    struct send copy = *x;
    copy.args = plan_value_list_clone(copy.args);
    copy.key = plan_value_option_clone(copy.key);
    return copy;
}
bool send_equal(const struct send *a, const struct send *b) {
    return a->pc == b->pc && a->index == b->index && str_id_equal(a->source, b->source) && plan_value_list_equal(a->args, b->args) && plan_value_option_equal(a->key, b->key);
}
int send_compare(const struct send *a, const struct send *b) {
    int order = (a->pc > b->pc) - (a->pc < b->pc);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = str_id_compare(a->source, b->source);
    if (!order) order = plan_value_list_compare(a->args, b->args);
    return order ? order : plan_value_option_compare(a->key, b->key);
}
struct core_data_work_core_data_failure_result core_data_work_core_data_failure_result_clone(const struct core_data_work_core_data_failure_result *x) {
    struct core_data_work_core_data_failure_result copy = *x;
    if (copy.ok) copy.value = core_data_work_clone(&copy.value);
    if (!copy.ok) copy.error = core_data_failure_clone(&copy.error);
    return copy;
}
bool core_data_work_core_data_failure_result_equal(const struct core_data_work_core_data_failure_result *a, const struct core_data_work_core_data_failure_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? core_data_work_equal(&a->value, &b->value) : core_data_failure_equal(&a->error, &b->error);
}
int core_data_work_core_data_failure_result_compare(const struct core_data_work_core_data_failure_result *a, const struct core_data_work_core_data_failure_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? core_data_work_compare(&a->value, &b->value) : core_data_failure_compare(&a->error, &b->error);
}
struct mutations_pending mutations_pending_clone(const struct mutations_pending *x) {
    struct mutations_pending copy = *x;
    copy.work = core_data_work_core_data_failure_result_clone(&copy.work);
    return copy;
}
bool mutations_pending_equal(const struct mutations_pending *a, const struct mutations_pending *b) {
    return str_id_equal(a->source, b->source) && size_option_equal(a->fetch, b->fetch) && core_data_work_core_data_failure_result_equal(&a->work, &b->work) && a->seq == b->seq;
}
int mutations_pending_compare(const struct mutations_pending *a, const struct mutations_pending *b) {
    int order = str_id_compare(a->source, b->source);
    if (!order) order = size_option_compare(a->fetch, b->fetch);
    if (!order) order = core_data_work_core_data_failure_result_compare(&a->work, &b->work);
    return order ? order : (a->seq > b->seq) - (a->seq < b->seq);
}
struct due due_clone(struct due x) {
    return x;
}
bool due_equal(struct due a, struct due b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case DUE_THEN:
        return a.then == b.then;
    case DUE_COMPLETION:
        return a.completion.first == b.completion.first && a.completion.second == b.completion.second;
    case DUE_QUEUE:
        return a.queue == b.queue;
    case DUE_TIMER:
        return a.timer == b.timer;
    case DUE_POLL:
        return a.poll == b.poll;
    case DUE_FEED:
        return a.feed == b.feed;
    case DUE_TIMEOUT:
        return a.timeout == b.timeout;
    default:
        return true;
    }
}
int due_compare(struct due a, struct due b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case DUE_THEN: {
        return (a.then > b.then) - (a.then < b.then);
    }
    case DUE_COMPLETION: {
        int order = (a.completion.first > b.completion.first) - (a.completion.first < b.completion.first);
        return order ? order : (a.completion.second > b.completion.second) - (a.completion.second < b.completion.second);
    }
    case DUE_QUEUE: {
        return (a.queue > b.queue) - (a.queue < b.queue);
    }
    case DUE_TIMER: {
        return (a.timer > b.timer) - (a.timer < b.timer);
    }
    case DUE_POLL: {
        return (a.poll > b.poll) - (a.poll < b.poll);
    }
    case DUE_FEED: {
        return (a.feed > b.feed) - (a.feed < b.feed);
    }
    case DUE_TIMEOUT: {
        return (a.timeout > b.timeout) - (a.timeout < b.timeout);
    }
    default:
        return 0;
    }
}
struct mutations_completion mutations_completion_clone(const struct mutations_completion *x) {
    struct mutations_completion copy = *x;
    copy.outcome = plan_value_option_clone(copy.outcome);
    copy.key = plan_value_option_clone(copy.key);
    return copy;
}
bool mutations_completion_equal(const struct mutations_completion *a, const struct mutations_completion *b) {
    return a->seq == b->seq && a->action == b->action && a->failed == b->failed && plan_value_option_equal(a->outcome, b->outcome) && plan_value_option_equal(a->key, b->key);
}
int mutations_completion_compare(const struct mutations_completion *a, const struct mutations_completion *b) {
    int order = (a->seq > b->seq) - (a->seq < b->seq);
    if (!order) order = (a->action > b->action) - (a->action < b->action);
    if (!order) order = (a->failed > b->failed) - (a->failed < b->failed);
    if (!order) order = plan_value_option_compare(a->outcome, b->outcome);
    return order ? order : plan_value_option_compare(a->key, b->key);
}
struct mutations_completion_list mutations_completion_list_clone(struct mutations_completion_list x) {
    struct mutations_completion_list copy = COPY(x);
    EACH (item, copy) *item = mutations_completion_clone(item);
    return copy;
}
bool mutations_completion_list_equal(struct mutations_completion_list a, struct mutations_completion_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(mutations_completion_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int mutations_completion_list_compare(struct mutations_completion_list a, struct mutations_completion_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = mutations_completion_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mutations_completion_list_x1 mutations_completion_list_x1_clone(const struct mutations_completion_list_x1 *x) {
    struct mutations_completion_list_x1 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = mutations_completion_list_clone(copy.at[i]);
    return copy;
}
bool mutations_completion_list_x1_equal(const struct mutations_completion_list_x1 *a, const struct mutations_completion_list_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(mutations_completion_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int mutations_completion_list_x1_compare(const struct mutations_completion_list_x1 *a, const struct mutations_completion_list_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = mutations_completion_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct completions completions_clone(const struct completions *x) {
    struct completions copy = *x;
    copy.value = mutations_completion_list_x1_clone(&copy.value);
    return copy;
}
bool completions_equal(const struct completions *a, const struct completions *b) {
    return mutations_completion_list_x1_equal(&a->value, &b->value);
}
int completions_compare(const struct completions *a, const struct completions *b) {
    return mutations_completion_list_x1_compare(&a->value, &b->value);
}
struct core_data_capability_u64_pair_list core_data_capability_u64_pair_list_clone(struct core_data_capability_u64_pair_list x) {
    struct core_data_capability_u64_pair_list copy = COPY(x);
    return copy;
}
bool core_data_capability_u64_pair_list_equal(struct core_data_capability_u64_pair_list a, struct core_data_capability_u64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_data_capability_u64_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_data_capability_u64_pair_list_compare(struct core_data_capability_u64_pair_list a, struct core_data_capability_u64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_data_capability_u64_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mutations_pending_shared_list mutations_pending_shared_list_clone(struct mutations_pending_shared_list x) {
    struct mutations_pending_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool mutations_pending_shared_list_equal(struct mutations_pending_shared_list a, struct mutations_pending_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && mutations_pending_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int mutations_pending_shared_list_compare(struct mutations_pending_shared_list a, struct mutations_pending_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : mutations_pending_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_due_pair u64_due_pair_clone(struct u64_due_pair x) {
    return x;
}
bool u64_due_pair_equal(struct u64_due_pair a, struct u64_due_pair b) {
    return a.first == b.first && due_equal(a.second, b.second);
}
int u64_due_pair_compare(struct u64_due_pair a, struct u64_due_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : due_compare(a.second, b.second);
}
struct u64_due_pair_option u64_due_pair_option_clone(struct u64_due_pair_option x) {
    return x;
}
bool u64_due_pair_option_equal(struct u64_due_pair_option a, struct u64_due_pair_option b) {
    return a.some == b.some && (!a.some || u64_due_pair_equal(a.value, b.value));
}
int u64_due_pair_option_compare(struct u64_due_pair_option a, struct u64_due_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_due_pair_compare(a.value, b.value);
}
struct mutation mutation_clone(const struct mutation *x) {
    struct mutation copy = *x;
    copy.active = core_data_capability_u64_pair_list_clone(copy.active);
    copy.waiting = mutations_pending_shared_list_clone(copy.waiting);
    copy.completions = completions_clone(&copy.completions);
    copy.keys = u64_plan_value_pair_list_clone(copy.keys);
    copy.failure = core_data_failure_option_clone(copy.failure);
    return copy;
}
bool mutation_equal(const struct mutation *a, const struct mutation *b) {
    return core_data_capability_u64_pair_list_equal(a->active, b->active) && mutations_pending_shared_list_equal(a->waiting, b->waiting) && a->follow == b->follow && completions_equal(&a->completions, &b->completions) && u64_due_pair_option_equal(a->armed, b->armed) && a->deferred == b->deferred && u64_plan_value_pair_list_equal(a->keys, b->keys) && a->concluded == b->concluded && core_data_failure_option_equal(a->failure, b->failure);
}
int mutation_compare(const struct mutation *a, const struct mutation *b) {
    int order = core_data_capability_u64_pair_list_compare(a->active, b->active);
    if (!order) order = mutations_pending_shared_list_compare(a->waiting, b->waiting);
    if (!order) order = (a->follow > b->follow) - (a->follow < b->follow);
    if (!order) order = completions_compare(&a->completions, &b->completions);
    if (!order) order = u64_due_pair_option_compare(a->armed, b->armed);
    if (!order) order = (a->deferred > b->deferred) - (a->deferred < b->deferred);
    if (!order) order = u64_plan_value_pair_list_compare(a->keys, b->keys);
    if (!order) order = (a->concluded > b->concluded) - (a->concluded < b->concluded);
    return order ? order : core_data_failure_option_compare(a->failure, b->failure);
}
struct mutation mutation_default(void) {
    return (struct mutation){.completions = completions_default()};
}
struct size_mutations_pending_pair_list size_mutations_pending_pair_list_clone(struct size_mutations_pending_pair_list x) {
    struct size_mutations_pending_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_mutations_pending_pair_clone(item);
    return copy;
}
bool size_mutations_pending_pair_list_equal(struct size_mutations_pending_pair_list a, struct size_mutations_pending_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_mutations_pending_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_mutations_pending_pair_list_compare(struct size_mutations_pending_pair_list a, struct size_mutations_pending_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_mutations_pending_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mutation_changes mutation_changes_clone(const struct mutation_changes *x) {
    struct mutation_changes copy = *x;
    copy.rows = size_mutation_map_clone(copy.rows);
    copy.opens = size_mutations_pending_pair_list_clone(copy.opens);
    copy.opening = size_size_map_clone(copy.opening);
    copy.drops = core_data_capability_list_clone(copy.drops);
    copy.refresh_writers = size_size_map_clone(copy.refresh_writers);
    copy.value = u32_plan_value_pair_option_clone(copy.value);
    copy.refresh = size_list_clone(copy.refresh);
    return copy;
}
bool mutation_changes_equal(const struct mutation_changes *a, const struct mutation_changes *b) {
    return size_mutation_map_equal(a->rows, b->rows) && size_mutations_pending_pair_list_equal(a->opens, b->opens) && size_size_map_equal(a->opening, b->opening) && core_data_capability_list_equal(a->drops, b->drops) && size_size_map_equal(a->refresh_writers, b->refresh_writers) && a->sent == b->sent && a->ended == b->ended && u32_plan_value_pair_option_equal(a->value, b->value) && size_list_equal(a->refresh, b->refresh);
}
int mutation_changes_compare(const struct mutation_changes *a, const struct mutation_changes *b) {
    int order = size_mutation_map_compare(a->rows, b->rows);
    if (!order) order = size_mutations_pending_pair_list_compare(a->opens, b->opens);
    if (!order) order = size_size_map_compare(a->opening, b->opening);
    if (!order) order = core_data_capability_list_compare(a->drops, b->drops);
    if (!order) order = size_size_map_compare(a->refresh_writers, b->refresh_writers);
    if (!order) order = (a->sent > b->sent) - (a->sent < b->sent);
    if (!order) order = (a->ended > b->ended) - (a->ended < b->ended);
    if (!order) order = u32_plan_value_pair_option_compare(a->value, b->value);
    return order ? order : size_list_compare(a->refresh, b->refresh);
}
struct continuation continuation_clone(const struct continuation *x) {
    struct continuation copy = *x;
    copy.next = plan_value_clone(&copy.next);
    return copy;
}
bool continuation_equal(const struct continuation *a, const struct continuation *b) {
    return a->generation == b->generation && plan_value_equal(&a->next, &b->next);
}
int continuation_compare(const struct continuation *a, const struct continuation *b) {
    int order = (a->generation > b->generation) - (a->generation < b->generation);
    return order ? order : plan_value_compare(&a->next, &b->next);
}
struct continuation_option continuation_option_clone(struct continuation_option x) {
    struct continuation_option copy = x;
    if (copy.some) copy.value = continuation_clone(&copy.value);
    return copy;
}
bool continuation_option_equal(struct continuation_option a, struct continuation_option b) {
    return a.some == b.some && (!a.some || continuation_equal(&a.value, &b.value));
}
int continuation_option_compare(struct continuation_option a, struct continuation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return continuation_compare(&a.value, &b.value);
}
struct pages_request pages_request_clone(const struct pages_request *x) {
    struct pages_request copy = *x;
    copy.cursor = plan_value_clone(&copy.cursor);
    return copy;
}
bool pages_request_equal(const struct pages_request *a, const struct pages_request *b) {
    return a->generation == b->generation && a->index == b->index && plan_value_equal(&a->cursor, &b->cursor);
}
int pages_request_compare(const struct pages_request *a, const struct pages_request *b) {
    int order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    return order ? order : plan_value_compare(&a->cursor, &b->cursor);
}
struct pages_request_option pages_request_option_clone(struct pages_request_option x) {
    struct pages_request_option copy = x;
    if (copy.some) copy.value = pages_request_clone(&copy.value);
    return copy;
}
bool pages_request_option_equal(struct pages_request_option a, struct pages_request_option b) {
    return a.some == b.some && (!a.some || pages_request_equal(&a.value, &b.value));
}
int pages_request_option_compare(struct pages_request_option a, struct pages_request_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return pages_request_compare(&a.value, &b.value);
}
struct pages_state pages_state_clone(const struct pages_state *x) {
    struct pages_state copy = *x;
    copy.query = plan_value_option_clone(copy.query);
    copy.committed = continuation_option_clone(copy.committed);
    copy.pending = pages_request_option_clone(copy.pending);
    copy.head_failure = core_data_failure_option_clone(copy.head_failure);
    copy.tail_failure = core_data_failure_option_clone(copy.tail_failure);
    return copy;
}
bool pages_state_equal(const struct pages_state *a, const struct pages_state *b) {
    return plan_value_option_equal(a->query, b->query) && a->generation == b->generation && continuation_option_equal(a->committed, b->committed) && pages_request_option_equal(a->pending, b->pending) && a->more == b->more && core_data_failure_option_equal(a->head_failure, b->head_failure) && core_data_failure_option_equal(a->tail_failure, b->tail_failure);
}
int pages_state_compare(const struct pages_state *a, const struct pages_state *b) {
    int order = plan_value_option_compare(a->query, b->query);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = continuation_option_compare(a->committed, b->committed);
    if (!order) order = pages_request_option_compare(a->pending, b->pending);
    if (!order) order = (a->more > b->more) - (a->more < b->more);
    if (!order) order = core_data_failure_option_compare(a->head_failure, b->head_failure);
    return order ? order : core_data_failure_option_compare(a->tail_failure, b->tail_failure);
}
struct size_projection_view_map size_projection_view_map_clone(struct size_projection_view_map x) {
    struct size_projection_view_map copy = COPY(x);
    EACH (item, copy) {
        item->value = projection_view_clone(&item->value);
    }
    return copy;
}
bool size_projection_view_map_equal(struct size_projection_view_map a, struct size_projection_view_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && projection_view_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_projection_view_map_compare(struct size_projection_view_map a, struct size_projection_view_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = projection_view_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct key_charges key_charges_clone(const struct key_charges *x) {
    struct key_charges copy = *x;
    copy.value = u32_size_map_clone(copy.value);
    return copy;
}
bool key_charges_equal(const struct key_charges *a, const struct key_charges *b) {
    return u32_size_map_equal(a->value, b->value);
}
int key_charges_compare(const struct key_charges *a, const struct key_charges *b) {
    return u32_size_map_compare(a->value, b->value);
}
struct costs costs_clone(const struct costs *x) {
    struct costs copy = *x;
    copy.lengths = plan_value_list_clone(copy.lengths);
    copy.keys = key_charges_clone(&copy.keys);
    return copy;
}
bool costs_equal(const struct costs *a, const struct costs *b) {
    return bounds_size_equal(a->size, b->size) && plan_value_list_equal(a->lengths, b->lengths) && key_charges_equal(&a->keys, &b->keys);
}
int costs_compare(const struct costs *a, const struct costs *b) {
    int order = bounds_size_compare(a->size, b->size);
    if (!order) order = plan_value_list_compare(a->lengths, b->lengths);
    return order ? order : key_charges_compare(&a->keys, &b->keys);
}
struct costs_option costs_option_clone(struct costs_option x) {
    struct costs_option copy = x;
    if (copy.some) copy.value = costs_clone(&copy.value);
    return copy;
}
bool costs_option_equal(struct costs_option a, struct costs_option b) {
    return a.some == b.some && (!a.some || costs_equal(&a.value, &b.value));
}
int costs_option_compare(struct costs_option a, struct costs_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return costs_compare(&a.value, &b.value);
}
struct projection_cache projection_cache_clone(const struct projection_cache *x) {
    struct projection_cache copy = *x;
    copy.views = size_projection_view_map_clone(copy.views);
    copy.costs = costs_option_clone(copy.costs);
    return copy;
}
bool projection_cache_equal(const struct projection_cache *a, const struct projection_cache *b) {
    return size_projection_view_map_equal(a->views, b->views) && costs_option_equal(a->costs, b->costs);
}
int projection_cache_compare(const struct projection_cache *a, const struct projection_cache *b) {
    int order = size_projection_view_map_compare(a->views, b->views);
    return order ? order : costs_option_compare(a->costs, b->costs);
}
struct core_data_pages_pages core_data_pages_pages_clone(const struct core_data_pages_pages *x) {
    struct core_data_pages_pages copy = *x;
    copy.query = core_eval_step_list_clone(copy.query);
    copy.next = core_eval_step_list_clone(copy.next);
    copy.state = pages_state_clone(&copy.state);
    copy.chunks = plan_value_list_clone(copy.chunks);
    copy.aggregate = plan_value_option_clone(copy.aggregate);
    copy.previous = plan_value_option_clone(copy.previous);
    copy.projection = projection_cache_clone(&copy.projection);
    return copy;
}
bool core_data_pages_pages_equal(const struct core_data_pages_pages *a, const struct core_data_pages_pages *b) {
    return a->ordinal == b->ordinal && a->max == b->max && a->cursor_ty == b->cursor_ty && core_eval_step_list_equal(a->query, b->query) && core_eval_step_list_equal(a->next, b->next) && pages_state_equal(&a->state, &b->state) && plan_value_list_equal(a->chunks, b->chunks) && plan_value_option_equal(a->aggregate, b->aggregate) && plan_value_option_equal(a->previous, b->previous) && projection_cache_equal(&a->projection, &b->projection);
}
int core_data_pages_pages_compare(const struct core_data_pages_pages *a, const struct core_data_pages_pages *b) {
    int order = (a->ordinal > b->ordinal) - (a->ordinal < b->ordinal);
    if (!order) order = (a->max > b->max) - (a->max < b->max);
    if (!order) order = (a->cursor_ty > b->cursor_ty) - (a->cursor_ty < b->cursor_ty);
    if (!order) order = core_eval_step_list_compare(a->query, b->query);
    if (!order) order = core_eval_step_list_compare(a->next, b->next);
    if (!order) order = pages_state_compare(&a->state, &b->state);
    if (!order) order = plan_value_list_compare(a->chunks, b->chunks);
    if (!order) order = plan_value_option_compare(a->aggregate, b->aggregate);
    if (!order) order = plan_value_option_compare(a->previous, b->previous);
    return order ? order : projection_cache_compare(&a->projection, &b->projection);
}
struct delta delta_clone(const struct delta *x) {
    struct delta copy = *x;
    switch (copy.kind) {
    case DELTA_PUT:
        copy.put.page = plan_value_clone(&copy.put.page);
        copy.put.costs = costs_clone(&copy.put.costs);
        break;
    default:
        break;
    }
    return copy;
}
bool delta_equal(const struct delta *a, const struct delta *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DELTA_PUT:
        return a->put.index == b->put.index && plan_value_equal(&a->put.page, &b->put.page) && costs_equal(&a->put.costs, &b->put.costs);
    default:
        return true;
    }
}
int delta_compare(const struct delta *a, const struct delta *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DELTA_PUT: {
        int order = (a->put.index > b->put.index) - (a->put.index < b->put.index);
        if (!order) order = plan_value_compare(&a->put.page, &b->put.page);
        return order ? order : costs_compare(&a->put.costs, &b->put.costs);
    }
    default:
        return 0;
    }
}
struct core_data_question_option core_data_question_option_clone(struct core_data_question_option x) {
    struct core_data_question_option copy = x;
    if (copy.some) copy.value = core_data_question_clone(&copy.value);
    return copy;
}
bool core_data_question_option_equal(struct core_data_question_option a, struct core_data_question_option b) {
    return a.some == b.some && (!a.some || core_data_question_equal(&a.value, &b.value));
}
int core_data_question_option_compare(struct core_data_question_option a, struct core_data_question_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_data_question_compare(&a.value, &b.value);
}
struct pages_change pages_change_clone(const struct pages_change *x) {
    struct pages_change copy = *x;
    copy.state = pages_state_clone(&copy.state);
    copy.delta = delta_clone(&copy.delta);
    copy.projections = size_plan_value_map_clone(copy.projections);
    copy.aggregate = plan_value_option_clone(copy.aggregate);
    copy.request = core_data_question_option_clone(copy.request);
    copy.replacement = plan_value_list_option_clone(copy.replacement);
    return copy;
}
bool pages_change_equal(const struct pages_change *a, const struct pages_change *b) {
    return pages_state_equal(&a->state, &b->state) && delta_equal(&a->delta, &b->delta) && a->has_more == b->has_more && a->capped == b->capped && a->answered == b->answered && size_plan_value_map_equal(a->projections, b->projections) && plan_value_option_equal(a->aggregate, b->aggregate) && core_data_question_option_equal(a->request, b->request) && plan_value_list_option_equal(a->replacement, b->replacement);
}
int pages_change_compare(const struct pages_change *a, const struct pages_change *b) {
    int order = pages_state_compare(&a->state, &b->state);
    if (!order) order = delta_compare(&a->delta, &b->delta);
    if (!order) order = (a->has_more > b->has_more) - (a->has_more < b->has_more);
    if (!order) order = (a->capped > b->capped) - (a->capped < b->capped);
    if (!order) order = (a->answered > b->answered) - (a->answered < b->answered);
    if (!order) order = size_plan_value_map_compare(a->projections, b->projections);
    if (!order) order = plan_value_option_compare(a->aggregate, b->aggregate);
    if (!order) order = core_data_question_option_compare(a->request, b->request);
    return order ? order : plan_value_list_option_compare(a->replacement, b->replacement);
}
struct projection_view projection_view_clone(const struct projection_view *x) {
    struct projection_view copy = *x;
    copy.value = plan_value_option_clone(copy.value);
    copy.previous = plan_value_option_clone(copy.previous);
    return copy;
}
bool projection_view_equal(const struct projection_view *a, const struct projection_view *b) {
    return page_projection_equal(a->flat, b->flat) && size_option_equal(a->maximum, b->maximum) && plan_value_option_equal(a->value, b->value) && plan_value_option_equal(a->previous, b->previous);
}
int projection_view_compare(const struct projection_view *a, const struct projection_view *b) {
    int order = page_projection_compare(a->flat, b->flat);
    if (!order) order = size_option_compare(a->maximum, b->maximum);
    if (!order) order = plan_value_option_compare(a->value, b->value);
    return order ? order : plan_value_option_compare(a->previous, b->previous);
}
struct projection_landing projection_landing_clone(const struct projection_landing *x) {
    struct projection_landing copy = *x;
    copy.append = plan_value_list_size_pair_option_clone(copy.append);
    return copy;
}
bool projection_landing_equal(const struct projection_landing *a, const struct projection_landing *b) {
    return a->cell == b->cell && (a->keys == b->keys || (a->keys && b->keys && key_charges_equal(a->keys, b->keys))) && plan_value_list_size_pair_option_equal(a->append, b->append);
}
int projection_landing_compare(const struct projection_landing *a, const struct projection_landing *b) {
    int order = (a->cell > b->cell) - (a->cell < b->cell);
    if (!order) order = (!a->keys || !b->keys ? !!a->keys - !!b->keys : key_charges_compare(a->keys, b->keys));
    return order ? order : plan_value_list_size_pair_option_compare(a->append, b->append);
}
struct polls_entry polls_entry_clone(const struct polls_entry *x) {
    struct polls_entry copy = *x;
    copy.value = plan_value_clone(&copy.value);
    return copy;
}
bool polls_entry_equal(const struct polls_entry *a, const struct polls_entry *b) {
    return a->resource == b->resource && a->ty == b->ty && a->period == b->period && a->next_ms == b->next_ms && a->seq == b->seq && f64_option_equal(a->marker, b->marker) && plan_value_equal(&a->value, &b->value);
}
int polls_entry_compare(const struct polls_entry *a, const struct polls_entry *b) {
    int order = (a->resource > b->resource) - (a->resource < b->resource);
    if (!order) order = (a->ty > b->ty) - (a->ty < b->ty);
    if (!order) order = (a->period > b->period) - (a->period < b->period);
    if (!order) order = (a->next_ms > b->next_ms) - (a->next_ms < b->next_ms);
    if (!order) order = (a->seq > b->seq) - (a->seq < b->seq);
    if (!order) order = f64_option_compare(a->marker, b->marker);
    return order ? order : plan_value_compare(&a->value, &b->value);
}
struct polls_entry_list polls_entry_list_clone(struct polls_entry_list x) {
    struct polls_entry_list copy = COPY(x);
    EACH (item, copy) *item = polls_entry_clone(item);
    return copy;
}
bool polls_entry_list_equal(struct polls_entry_list a, struct polls_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(polls_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int polls_entry_list_compare(struct polls_entry_list a, struct polls_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = polls_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct polls_samples polls_samples_clone(const struct polls_samples *x) {
    struct polls_samples copy = *x;
    copy.entries = polls_entry_list_clone(copy.entries);
    return copy;
}
bool polls_samples_equal(const struct polls_samples *a, const struct polls_samples *b) {
    return polls_entry_list_equal(a->entries, b->entries);
}
int polls_samples_compare(const struct polls_samples *a, const struct polls_samples *b) {
    return polls_entry_list_compare(a->entries, b->entries);
}
struct timeouts_limit timeouts_limit_clone(const struct timeouts_limit *x) {
    return *x;
}
bool timeouts_limit_equal(const struct timeouts_limit *a, const struct timeouts_limit *b) {
    return a->ticket == b->ticket && a->at == b->at && a->extended == b->extended;
}
int timeouts_limit_compare(const struct timeouts_limit *a, const struct timeouts_limit *b) {
    int order = (a->ticket > b->ticket) - (a->ticket < b->ticket);
    if (!order) order = (a->at > b->at) - (a->at < b->at);
    return order ? order : (a->extended > b->extended) - (a->extended < b->extended);
}
struct plan_value_core_data_failure_result plan_value_core_data_failure_result_clone(const struct plan_value_core_data_failure_result *x) {
    struct plan_value_core_data_failure_result copy = *x;
    if (copy.ok) copy.value = plan_value_clone(&copy.value);
    if (!copy.ok) copy.error = core_data_failure_clone(&copy.error);
    return copy;
}
bool plan_value_core_data_failure_result_equal(const struct plan_value_core_data_failure_result *a, const struct plan_value_core_data_failure_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? plan_value_equal(&a->value, &b->value) : core_data_failure_equal(&a->error, &b->error);
}
int plan_value_core_data_failure_result_compare(const struct plan_value_core_data_failure_result *a, const struct plan_value_core_data_failure_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? plan_value_compare(&a->value, &b->value) : core_data_failure_compare(&a->error, &b->error);
}
struct size_core_data_question_map size_core_data_question_map_clone(struct size_core_data_question_map x) {
    struct size_core_data_question_map copy = COPY(x);
    EACH (item, copy) {
        item->value = core_data_question_clone(&item->value);
    }
    return copy;
}
bool size_core_data_question_map_equal(struct size_core_data_question_map a, struct size_core_data_question_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && core_data_question_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_core_data_question_map_compare(struct size_core_data_question_map a, struct size_core_data_question_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = core_data_question_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_core_data_question_map_option size_core_data_question_map_option_clone(struct size_core_data_question_map_option x) {
    struct size_core_data_question_map_option copy = x;
    if (copy.some) copy.value = size_core_data_question_map_clone(copy.value);
    return copy;
}
bool size_core_data_question_map_option_equal(struct size_core_data_question_map_option a, struct size_core_data_question_map_option b) {
    return a.some == b.some && (!a.some || size_core_data_question_map_equal(a.value, b.value));
}
int size_core_data_question_map_option_compare(struct size_core_data_question_map_option a, struct size_core_data_question_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_core_data_question_map_compare(a.value, b.value);
}
struct core_data_terminal_surface_sample_option core_data_terminal_surface_sample_option_clone(struct core_data_terminal_surface_sample_option x) {
    return x;
}
bool core_data_terminal_surface_sample_option_equal(struct core_data_terminal_surface_sample_option a, struct core_data_terminal_surface_sample_option b) {
    return a.some == b.some && (!a.some || core_data_terminal_surface_sample_equal(&a.value, &b.value));
}
int core_data_terminal_surface_sample_option_compare(struct core_data_terminal_surface_sample_option a, struct core_data_terminal_surface_sample_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_data_terminal_surface_sample_compare(&a.value, &b.value);
}
struct host_facts_option host_facts_option_clone(struct host_facts_option x) {
    struct host_facts_option copy = x;
    if (copy.some) copy.value = host_facts_clone(&copy.value);
    return copy;
}
bool host_facts_option_equal(struct host_facts_option a, struct host_facts_option b) {
    return a.some == b.some && (!a.some || host_facts_equal(&a.value, &b.value));
}
int host_facts_option_compare(struct host_facts_option a, struct host_facts_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return host_facts_compare(&a.value, &b.value);
}
struct f64_due_pair f64_due_pair_clone(struct f64_due_pair x) {
    return x;
}
bool f64_due_pair_equal(struct f64_due_pair a, struct f64_due_pair b) {
    return a.first == b.first && due_equal(a.second, b.second);
}
int f64_due_pair_compare(struct f64_due_pair a, struct f64_due_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : due_compare(a.second, b.second);
}
struct f64_due_pair_option f64_due_pair_option_clone(struct f64_due_pair_option x) {
    return x;
}
bool f64_due_pair_option_equal(struct f64_due_pair_option a, struct f64_due_pair_option b) {
    return a.some == b.some && (!a.some || f64_due_pair_equal(a.value, b.value));
}
int f64_due_pair_option_compare(struct f64_due_pair_option a, struct f64_due_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_due_pair_compare(a.value, b.value);
}
struct core_data_work_option core_data_work_option_clone(struct core_data_work_option x) {
    struct core_data_work_option copy = x;
    if (copy.some) copy.value = core_data_work_clone(&copy.value);
    return copy;
}
bool core_data_work_option_equal(struct core_data_work_option a, struct core_data_work_option b) {
    return a.some == b.some && (!a.some || core_data_work_equal(&a.value, &b.value));
}
int core_data_work_option_compare(struct core_data_work_option a, struct core_data_work_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_data_work_compare(&a.value, &b.value);
}
struct hearing_option hearing_option_clone(struct hearing_option x) {
    return x;
}
bool hearing_option_equal(struct hearing_option a, struct hearing_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int hearing_option_compare(struct hearing_option a, struct hearing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct core_data_target_option core_data_target_option_clone(struct core_data_target_option x) {
    return x;
}
bool core_data_target_option_equal(struct core_data_target_option a, struct core_data_target_option b) {
    return a.some == b.some && (!a.some || core_data_target_equal(&a.value, &b.value));
}
int core_data_target_option_compare(struct core_data_target_option a, struct core_data_target_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_data_target_compare(&a.value, &b.value);
}
struct core_data_target_u64_core_data_failure_triple core_data_target_u64_core_data_failure_triple_clone(const struct core_data_target_u64_core_data_failure_triple *x) {
    struct core_data_target_u64_core_data_failure_triple copy = *x;
    copy.third = core_data_failure_clone(&copy.third);
    return copy;
}
bool core_data_target_u64_core_data_failure_triple_equal(const struct core_data_target_u64_core_data_failure_triple *a, const struct core_data_target_u64_core_data_failure_triple *b) {
    return core_data_target_equal(&a->first, &b->first) && a->second == b->second && core_data_failure_equal(&a->third, &b->third);
}
int core_data_target_u64_core_data_failure_triple_compare(const struct core_data_target_u64_core_data_failure_triple *a, const struct core_data_target_u64_core_data_failure_triple *b) {
    int order = core_data_target_compare(&a->first, &b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : core_data_failure_compare(&a->third, &b->third);
}
struct send_list send_list_clone(struct send_list x) {
    struct send_list copy = COPY(x);
    EACH (item, copy) *item = send_clone(item);
    return copy;
}
bool send_list_equal(struct send_list a, struct send_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(send_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int send_list_compare(struct send_list a, struct send_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = send_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_data_capability_plan_value_core_data_failure_result_pair core_data_capability_plan_value_core_data_failure_result_pair_clone(const struct core_data_capability_plan_value_core_data_failure_result_pair *x) {
    struct core_data_capability_plan_value_core_data_failure_result_pair copy = *x;
    copy.second = plan_value_core_data_failure_result_clone(&copy.second);
    return copy;
}
bool core_data_capability_plan_value_core_data_failure_result_pair_equal(const struct core_data_capability_plan_value_core_data_failure_result_pair *a, const struct core_data_capability_plan_value_core_data_failure_result_pair *b) {
    return core_data_capability_equal(&a->first, &b->first) && plan_value_core_data_failure_result_equal(&a->second, &b->second);
}
int core_data_capability_plan_value_core_data_failure_result_pair_compare(const struct core_data_capability_plan_value_core_data_failure_result_pair *a, const struct core_data_capability_plan_value_core_data_failure_result_pair *b) {
    int order = core_data_capability_compare(&a->first, &b->first);
    return order ? order : plan_value_core_data_failure_result_compare(&a->second, &b->second);
}
struct core_data_capability_plan_value_core_data_failure_result_pair_option core_data_capability_plan_value_core_data_failure_result_pair_option_clone(struct core_data_capability_plan_value_core_data_failure_result_pair_option x) {
    struct core_data_capability_plan_value_core_data_failure_result_pair_option copy = x;
    if (copy.some) copy.value = core_data_capability_plan_value_core_data_failure_result_pair_clone(&copy.value);
    return copy;
}
bool core_data_capability_plan_value_core_data_failure_result_pair_option_equal(struct core_data_capability_plan_value_core_data_failure_result_pair_option a, struct core_data_capability_plan_value_core_data_failure_result_pair_option b) {
    return a.some == b.some && (!a.some || core_data_capability_plan_value_core_data_failure_result_pair_equal(&a.value, &b.value));
}
int core_data_capability_plan_value_core_data_failure_result_pair_option_compare(struct core_data_capability_plan_value_core_data_failure_result_pair_option a, struct core_data_capability_plan_value_core_data_failure_result_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_data_capability_plan_value_core_data_failure_result_pair_compare(&a.value, &b.value);
}
struct mutation_effects_option mutation_effects_option_clone(struct mutation_effects_option x) {
    struct mutation_effects_option copy = x;
    if (copy.some) copy.value = mutation_effects_clone(&copy.value);
    return copy;
}
bool mutation_effects_option_equal(struct mutation_effects_option a, struct mutation_effects_option b) {
    return a.some == b.some && (!a.some || mutation_effects_equal(&a.value, &b.value));
}
int mutation_effects_option_compare(struct mutation_effects_option a, struct mutation_effects_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return mutation_effects_compare(&a.value, &b.value);
}
struct size_bool_core_data_failure_option_triple size_bool_core_data_failure_option_triple_clone(const struct size_bool_core_data_failure_option_triple *x) {
    struct size_bool_core_data_failure_option_triple copy = *x;
    copy.third = core_data_failure_option_clone(copy.third);
    return copy;
}
bool size_bool_core_data_failure_option_triple_equal(const struct size_bool_core_data_failure_option_triple *a, const struct size_bool_core_data_failure_option_triple *b) {
    return a->first == b->first && a->second == b->second && core_data_failure_option_equal(a->third, b->third);
}
int size_bool_core_data_failure_option_triple_compare(const struct size_bool_core_data_failure_option_triple *a, const struct size_bool_core_data_failure_option_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : core_data_failure_option_compare(a->third, b->third);
}
struct root_reads_option root_reads_option_clone(struct root_reads_option x) {
    struct root_reads_option copy = x;
    if (copy.some) copy.value = root_reads_clone(&copy.value);
    return copy;
}
bool root_reads_option_equal(struct root_reads_option a, struct root_reads_option b) {
    return a.some == b.some && (!a.some || root_reads_equal(&a.value, &b.value));
}
int root_reads_option_compare(struct root_reads_option a, struct root_reads_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return root_reads_compare(&a.value, &b.value);
}
struct book_mut_size_core_data_question_map_pair book_mut_size_core_data_question_map_pair_clone(const struct book_mut_size_core_data_question_map_pair *x) {
    struct book_mut_size_core_data_question_map_pair copy = *x;
    copy.second = size_core_data_question_map_clone(copy.second);
    return copy;
}
bool book_mut_size_core_data_question_map_pair_equal(const struct book_mut_size_core_data_question_map_pair *a, const struct book_mut_size_core_data_question_map_pair *b) {
    return a->first == b->first && size_core_data_question_map_equal(a->second, b->second);
}
int book_mut_size_core_data_question_map_pair_compare(const struct book_mut_size_core_data_question_map_pair *a, const struct book_mut_size_core_data_question_map_pair *b) {
    int order = 0;
    return order ? order : size_core_data_question_map_compare(a->second, b->second);
}
struct book_mut_size_core_data_question_map_pair_option book_mut_size_core_data_question_map_pair_option_clone(struct book_mut_size_core_data_question_map_pair_option x) {
    struct book_mut_size_core_data_question_map_pair_option copy = x;
    if (copy.some) copy.value = book_mut_size_core_data_question_map_pair_clone(&copy.value);
    return copy;
}
bool book_mut_size_core_data_question_map_pair_option_equal(struct book_mut_size_core_data_question_map_pair_option a, struct book_mut_size_core_data_question_map_pair_option b) {
    return a.some == b.some && (!a.some || book_mut_size_core_data_question_map_pair_equal(&a.value, &b.value));
}
int book_mut_size_core_data_question_map_pair_option_compare(struct book_mut_size_core_data_question_map_pair_option a, struct book_mut_size_core_data_question_map_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return book_mut_size_core_data_question_map_pair_compare(&a.value, &b.value);
}
struct viewport_reader viewport_reader_clone(struct viewport_reader x) {
    return x;
}
bool viewport_reader_equal(struct viewport_reader a, struct viewport_reader b) {
    return a.call == b.call;
}
int viewport_reader_compare(struct viewport_reader a, struct viewport_reader b) {
    return 0;
}
struct viewport_reader_core_data_viewport_sample_pair viewport_reader_core_data_viewport_sample_pair_clone(const struct viewport_reader_core_data_viewport_sample_pair *x) {
    return *x;
}
bool viewport_reader_core_data_viewport_sample_pair_equal(const struct viewport_reader_core_data_viewport_sample_pair *a, const struct viewport_reader_core_data_viewport_sample_pair *b) {
    return viewport_reader_equal(a->first, b->first) && core_data_viewport_sample_equal(&a->second, &b->second);
}
int viewport_reader_core_data_viewport_sample_pair_compare(const struct viewport_reader_core_data_viewport_sample_pair *a, const struct viewport_reader_core_data_viewport_sample_pair *b) {
    int order = viewport_reader_compare(a->first, b->first);
    return order ? order : core_data_viewport_sample_compare(&a->second, &b->second);
}
struct viewport_reader_core_data_viewport_sample_pair_option viewport_reader_core_data_viewport_sample_pair_option_clone(struct viewport_reader_core_data_viewport_sample_pair_option x) {
    return x;
}
bool viewport_reader_core_data_viewport_sample_pair_option_equal(struct viewport_reader_core_data_viewport_sample_pair_option a, struct viewport_reader_core_data_viewport_sample_pair_option b) {
    return a.some == b.some && (!a.some || viewport_reader_core_data_viewport_sample_pair_equal(&a.value, &b.value));
}
int viewport_reader_core_data_viewport_sample_pair_option_compare(struct viewport_reader_core_data_viewport_sample_pair_option a, struct viewport_reader_core_data_viewport_sample_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return viewport_reader_core_data_viewport_sample_pair_compare(&a.value, &b.value);
}
struct member_key_size_map member_key_size_map_clone(struct member_key_size_map x) {
    struct member_key_size_map copy = COPY(x);
    return copy;
}
bool member_key_size_map_equal(struct member_key_size_map a, struct member_key_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(member_key_equal(&a.at[i].key, &b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int member_key_size_map_compare(struct member_key_size_map a, struct member_key_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = member_key_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct members_positions_list members_positions_list_clone(struct members_positions_list x) {
    struct members_positions_list copy = COPY(x);
    EACH (item, copy) *item = members_positions_clone(item);
    return copy;
}
bool members_positions_list_equal(struct members_positions_list a, struct members_positions_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(members_positions_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int members_positions_list_compare(struct members_positions_list a, struct members_positions_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = members_positions_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_core_data_work_pair size_core_data_work_pair_clone(const struct size_core_data_work_pair *x) {
    struct size_core_data_work_pair copy = *x;
    copy.second = core_data_work_clone(&copy.second);
    return copy;
}
bool size_core_data_work_pair_equal(const struct size_core_data_work_pair *a, const struct size_core_data_work_pair *b) {
    return a->first == b->first && core_data_work_equal(&a->second, &b->second);
}
int size_core_data_work_pair_compare(const struct size_core_data_work_pair *a, const struct size_core_data_work_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : core_data_work_compare(&a->second, &b->second);
}
struct core_data_capability_core_data_work_pair core_data_capability_core_data_work_pair_clone(const struct core_data_capability_core_data_work_pair *x) {
    struct core_data_capability_core_data_work_pair copy = *x;
    copy.second = core_data_work_clone(&copy.second);
    return copy;
}
bool core_data_capability_core_data_work_pair_equal(const struct core_data_capability_core_data_work_pair *a, const struct core_data_capability_core_data_work_pair *b) {
    return core_data_capability_equal(&a->first, &b->first) && core_data_work_equal(&a->second, &b->second);
}
int core_data_capability_core_data_work_pair_compare(const struct core_data_capability_core_data_work_pair *a, const struct core_data_capability_core_data_work_pair *b) {
    int order = core_data_capability_compare(&a->first, &b->first);
    return order ? order : core_data_work_compare(&a->second, &b->second);
}
struct core_data_capability_core_data_target_core_data_work_triple core_data_capability_core_data_target_core_data_work_triple_clone(const struct core_data_capability_core_data_target_core_data_work_triple *x) {
    struct core_data_capability_core_data_target_core_data_work_triple copy = *x;
    copy.third = core_data_work_clone(&copy.third);
    return copy;
}
bool core_data_capability_core_data_target_core_data_work_triple_equal(const struct core_data_capability_core_data_target_core_data_work_triple *a, const struct core_data_capability_core_data_target_core_data_work_triple *b) {
    return core_data_capability_equal(&a->first, &b->first) && core_data_target_equal(&a->second, &b->second) && core_data_work_equal(&a->third, &b->third);
}
int core_data_capability_core_data_target_core_data_work_triple_compare(const struct core_data_capability_core_data_target_core_data_work_triple *a, const struct core_data_capability_core_data_target_core_data_work_triple *b) {
    int order = core_data_capability_compare(&a->first, &b->first);
    if (!order) order = core_data_target_compare(&a->second, &b->second);
    return order ? order : core_data_work_compare(&a->third, &b->third);
}
struct core_data_capability_u64_pair core_data_capability_u64_pair_clone(const struct core_data_capability_u64_pair *x) {
    return *x;
}
bool core_data_capability_u64_pair_equal(const struct core_data_capability_u64_pair *a, const struct core_data_capability_u64_pair *b) {
    return core_data_capability_equal(&a->first, &b->first) && a->second == b->second;
}
int core_data_capability_u64_pair_compare(const struct core_data_capability_u64_pair *a, const struct core_data_capability_u64_pair *b) {
    int order = core_data_capability_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct size_mutations_pending_pair size_mutations_pending_pair_clone(const struct size_mutations_pending_pair *x) {
    struct size_mutations_pending_pair copy = *x;
    copy.second = mutations_pending_clone(&copy.second);
    return copy;
}
bool size_mutations_pending_pair_equal(const struct size_mutations_pending_pair *a, const struct size_mutations_pending_pair *b) {
    return a->first == b->first && mutations_pending_equal(&a->second, &b->second);
}
int size_mutations_pending_pair_compare(const struct size_mutations_pending_pair *a, const struct size_mutations_pending_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : mutations_pending_compare(&a->second, &b->second);
}
struct size_members_live_ref_map size_members_live_ref_map_clone(struct size_members_live_ref_map x) {
    struct size_members_live_ref_map copy = COPY(x);
    return copy;
}
bool size_members_live_ref_map_equal(struct size_members_live_ref_map a, struct size_members_live_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && members_live_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int size_members_live_ref_map_compare(struct size_members_live_ref_map a, struct size_members_live_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : members_live_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_members_live_ref_pair_list size_members_live_ref_pair_list_clone(struct size_members_live_ref_pair_list x) {
    struct size_members_live_ref_pair_list copy = COPY(x);
    return copy;
}
bool size_members_live_ref_pair_list_equal(struct size_members_live_ref_pair_list a, struct size_members_live_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_members_live_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_members_live_ref_pair_list_compare(struct size_members_live_ref_pair_list a, struct size_members_live_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_members_live_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_members_live_ref_pair size_members_live_ref_pair_clone(struct size_members_live_ref_pair x) {
    return x;
}
bool size_members_live_ref_pair_equal(struct size_members_live_ref_pair a, struct size_members_live_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && members_live_equal(a.second, b.second)));
}
int size_members_live_ref_pair_compare(struct size_members_live_ref_pair a, struct size_members_live_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : members_live_compare(a.second, b.second));
}
struct size_kept_measured_map size_kept_measured_map_clone(struct size_kept_measured_map x) {
    struct size_kept_measured_map copy = COPY(x);
    EACH (item, copy) {
        item->value = kept_measured_clone(&item->value);
    }
    return copy;
}
bool size_kept_measured_map_equal(struct size_kept_measured_map a, struct size_kept_measured_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && kept_measured_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_kept_measured_map_compare(struct size_kept_measured_map a, struct size_kept_measured_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = kept_measured_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_data_capability_core_data_target_pair core_data_capability_core_data_target_pair_clone(const struct core_data_capability_core_data_target_pair *x) {
    return *x;
}
bool core_data_capability_core_data_target_pair_equal(const struct core_data_capability_core_data_target_pair *a, const struct core_data_capability_core_data_target_pair *b) {
    return core_data_capability_equal(&a->first, &b->first) && core_data_target_equal(&a->second, &b->second);
}
int core_data_capability_core_data_target_pair_compare(const struct core_data_capability_core_data_target_pair *a, const struct core_data_capability_core_data_target_pair *b) {
    int order = core_data_capability_compare(&a->first, &b->first);
    return order ? order : core_data_target_compare(&a->second, &b->second);
}
struct size_members_edit_box_pair_list size_members_edit_box_pair_list_clone(struct size_members_edit_box_pair_list x) {
    struct size_members_edit_box_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_members_edit_box_pair_clone(item);
    return copy;
}
bool size_members_edit_box_pair_list_equal(struct size_members_edit_box_pair_list a, struct size_members_edit_box_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_members_edit_box_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_members_edit_box_pair_list_compare(struct size_members_edit_box_pair_list a, struct size_members_edit_box_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_members_edit_box_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_members_edit_box_pair size_members_edit_box_pair_clone(const struct size_members_edit_box_pair *x) {
    struct size_members_edit_box_pair copy = *x;
    copy.second = copy.second ? BOX(members_edit_clone(copy.second)) : nullptr;
    return copy;
}
bool size_members_edit_box_pair_equal(const struct size_members_edit_box_pair *a, const struct size_members_edit_box_pair *b) {
    return a->first == b->first && (a->second == b->second || (a->second && b->second && members_edit_equal(a->second, b->second)));
}
int size_members_edit_box_pair_compare(const struct size_members_edit_box_pair *a, const struct size_members_edit_box_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : members_edit_compare(a->second, b->second));
}
struct size_core_data_work_map size_core_data_work_map_clone(struct size_core_data_work_map x) {
    struct size_core_data_work_map copy = COPY(x);
    EACH (item, copy) {
        item->value = core_data_work_clone(&item->value);
    }
    return copy;
}
bool size_core_data_work_map_equal(struct size_core_data_work_map a, struct size_core_data_work_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && core_data_work_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_core_data_work_map_compare(struct size_core_data_work_map a, struct size_core_data_work_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = core_data_work_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_projection_view_map_map size_size_projection_view_map_map_clone(struct size_size_projection_view_map_map x) {
    struct size_size_projection_view_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_projection_view_map_clone(item->value);
    }
    return copy;
}
bool size_size_projection_view_map_map_equal(struct size_size_projection_view_map_map a, struct size_size_projection_view_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && size_projection_view_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_size_projection_view_map_map_compare(struct size_size_projection_view_map_map a, struct size_size_projection_view_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = size_projection_view_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct projection_landing_option projection_landing_option_clone(struct projection_landing_option x) {
    struct projection_landing_option copy = x;
    if (copy.some) copy.value = projection_landing_clone(&copy.value);
    return copy;
}
bool projection_landing_option_equal(struct projection_landing_option a, struct projection_landing_option b) {
    return a.some == b.some && (!a.some || projection_landing_equal(&a.value, &b.value));
}
int projection_landing_option_compare(struct projection_landing_option a, struct projection_landing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return projection_landing_compare(&a.value, &b.value);
}
struct core_data_question_bool_pair core_data_question_bool_pair_clone(const struct core_data_question_bool_pair *x) {
    struct core_data_question_bool_pair copy = *x;
    copy.first = core_data_question_clone(&copy.first);
    return copy;
}
bool core_data_question_bool_pair_equal(const struct core_data_question_bool_pair *a, const struct core_data_question_bool_pair *b) {
    return core_data_question_equal(&a->first, &b->first) && a->second == b->second;
}
int core_data_question_bool_pair_compare(const struct core_data_question_bool_pair *a, const struct core_data_question_bool_pair *b) {
    int order = core_data_question_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct core_data_question_bool_pair_option core_data_question_bool_pair_option_clone(struct core_data_question_bool_pair_option x) {
    struct core_data_question_bool_pair_option copy = x;
    if (copy.some) copy.value = core_data_question_bool_pair_clone(&copy.value);
    return copy;
}
bool core_data_question_bool_pair_option_equal(struct core_data_question_bool_pair_option a, struct core_data_question_bool_pair_option b) {
    return a.some == b.some && (!a.some || core_data_question_bool_pair_equal(&a.value, &b.value));
}
int core_data_question_bool_pair_option_compare(struct core_data_question_bool_pair_option a, struct core_data_question_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_data_question_bool_pair_compare(&a.value, &b.value);
}
struct polls_entry_option polls_entry_option_clone(struct polls_entry_option x) {
    struct polls_entry_option copy = x;
    if (copy.some) copy.value = polls_entry_clone(&copy.value);
    return copy;
}
bool polls_entry_option_equal(struct polls_entry_option a, struct polls_entry_option b) {
    return a.some == b.some && (!a.some || polls_entry_equal(&a.value, &b.value));
}
int polls_entry_option_compare(struct polls_entry_option a, struct polls_entry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return polls_entry_compare(&a.value, &b.value);
}
struct core_data_viewport_sample_option core_data_viewport_sample_option_clone(struct core_data_viewport_sample_option x) {
    return x;
}
bool core_data_viewport_sample_option_equal(struct core_data_viewport_sample_option a, struct core_data_viewport_sample_option b) {
    return a.some == b.some && (!a.some || core_data_viewport_sample_equal(&a.value, &b.value));
}
int core_data_viewport_sample_option_compare(struct core_data_viewport_sample_option a, struct core_data_viewport_sample_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_data_viewport_sample_compare(&a.value, &b.value);
}
struct size_sweeps_row_pair size_sweeps_row_pair_clone(struct size_sweeps_row_pair x) {
    return x;
}
bool size_sweeps_row_pair_equal(struct size_sweeps_row_pair a, struct size_sweeps_row_pair b) {
    return a.first == b.first && sweeps_row_equal(a.second, b.second);
}
int size_sweeps_row_pair_compare(struct size_sweeps_row_pair a, struct size_sweeps_row_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : sweeps_row_compare(a.second, b.second);
}
struct size_sweeps_row_pair_option size_sweeps_row_pair_option_clone(struct size_sweeps_row_pair_option x) {
    return x;
}
bool size_sweeps_row_pair_option_equal(struct size_sweeps_row_pair_option a, struct size_sweeps_row_pair_option b) {
    return a.some == b.some && (!a.some || size_sweeps_row_pair_equal(a.value, b.value));
}
int size_sweeps_row_pair_option_compare(struct size_sweeps_row_pair_option a, struct size_sweeps_row_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_sweeps_row_pair_compare(a.value, b.value);
}
struct kept_image_option kept_image_option_clone(struct kept_image_option x) {
    struct kept_image_option copy = x;
    if (copy.some) copy.value = kept_image_clone(&copy.value);
    return copy;
}
bool kept_image_option_equal(struct kept_image_option a, struct kept_image_option b) {
    return a.some == b.some && (!a.some || kept_image_equal(&a.value, &b.value));
}
int kept_image_option_compare(struct kept_image_option a, struct kept_image_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return kept_image_compare(&a.value, &b.value);
}
struct plan_value_ref_core_data_failure_result plan_value_ref_core_data_failure_result_clone(const struct plan_value_ref_core_data_failure_result *x) {
    struct plan_value_ref_core_data_failure_result copy = *x;
    if (!copy.ok) copy.error = core_data_failure_clone(&copy.error);
    return copy;
}
bool plan_value_ref_core_data_failure_result_equal(const struct plan_value_ref_core_data_failure_result *a, const struct plan_value_ref_core_data_failure_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? (a->value == b->value || (a->value && b->value && plan_value_equal(a->value, b->value))) : core_data_failure_equal(&a->error, &b->error);
}
int plan_value_ref_core_data_failure_result_compare(const struct plan_value_ref_core_data_failure_result *a, const struct plan_value_ref_core_data_failure_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? (!a->value || !b->value ? !!a->value - !!b->value : plan_value_compare(a->value, b->value)) : core_data_failure_compare(&a->error, &b->error);
}
struct plan_value_list_core_data_work_pair plan_value_list_core_data_work_pair_clone(const struct plan_value_list_core_data_work_pair *x) {
    struct plan_value_list_core_data_work_pair copy = *x;
    copy.first = plan_value_list_clone(copy.first);
    copy.second = core_data_work_clone(&copy.second);
    return copy;
}
bool plan_value_list_core_data_work_pair_equal(const struct plan_value_list_core_data_work_pair *a, const struct plan_value_list_core_data_work_pair *b) {
    return plan_value_list_equal(a->first, b->first) && core_data_work_equal(&a->second, &b->second);
}
int plan_value_list_core_data_work_pair_compare(const struct plan_value_list_core_data_work_pair *a, const struct plan_value_list_core_data_work_pair *b) {
    int order = plan_value_list_compare(a->first, b->first);
    return order ? order : core_data_work_compare(&a->second, &b->second);
}
struct plan_value_list_core_data_work_pair_option plan_value_list_core_data_work_pair_option_clone(struct plan_value_list_core_data_work_pair_option x) {
    struct plan_value_list_core_data_work_pair_option copy = x;
    if (copy.some) copy.value = plan_value_list_core_data_work_pair_clone(&copy.value);
    return copy;
}
bool plan_value_list_core_data_work_pair_option_equal(struct plan_value_list_core_data_work_pair_option a, struct plan_value_list_core_data_work_pair_option b) {
    return a.some == b.some && (!a.some || plan_value_list_core_data_work_pair_equal(&a.value, &b.value));
}
int plan_value_list_core_data_work_pair_option_compare(struct plan_value_list_core_data_work_pair_option a, struct plan_value_list_core_data_work_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_value_list_core_data_work_pair_compare(&a.value, &b.value);
}
struct book_mut_size_pair book_mut_size_pair_clone(struct book_mut_size_pair x) {
    return x;
}
bool book_mut_size_pair_equal(struct book_mut_size_pair a, struct book_mut_size_pair b) {
    return a.first == b.first && a.second == b.second;
}
int book_mut_size_pair_compare(struct book_mut_size_pair a, struct book_mut_size_pair b) {
    int order = 0;
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct book_mut_size_pair_option book_mut_size_pair_option_clone(struct book_mut_size_pair_option x) {
    return x;
}
bool book_mut_size_pair_option_equal(struct book_mut_size_pair_option a, struct book_mut_size_pair_option b) {
    return a.some == b.some && (!a.some || book_mut_size_pair_equal(a.value, b.value));
}
int book_mut_size_pair_option_compare(struct book_mut_size_pair_option a, struct book_mut_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return book_mut_size_pair_compare(a.value, b.value);
}
struct size_core_data_capability_u64_triple size_core_data_capability_u64_triple_clone(const struct size_core_data_capability_u64_triple *x) {
    return *x;
}
bool size_core_data_capability_u64_triple_equal(const struct size_core_data_capability_u64_triple *a, const struct size_core_data_capability_u64_triple *b) {
    return a->first == b->first && core_data_capability_equal(&a->second, &b->second) && a->third == b->third;
}
int size_core_data_capability_u64_triple_compare(const struct size_core_data_capability_u64_triple *a, const struct size_core_data_capability_u64_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = core_data_capability_compare(&a->second, &b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct size_core_data_capability_u64_triple_list size_core_data_capability_u64_triple_list_clone(struct size_core_data_capability_u64_triple_list x) {
    struct size_core_data_capability_u64_triple_list copy = COPY(x);
    return copy;
}
bool size_core_data_capability_u64_triple_list_equal(struct size_core_data_capability_u64_triple_list a, struct size_core_data_capability_u64_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_core_data_capability_u64_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_core_data_capability_u64_triple_list_compare(struct size_core_data_capability_u64_triple_list a, struct size_core_data_capability_u64_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_core_data_capability_u64_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_slice_pair_option_host_facts_option_pair u32_slice_pair_option_host_facts_option_pair_clone(const struct u32_slice_pair_option_host_facts_option_pair *x) {
    struct u32_slice_pair_option_host_facts_option_pair copy = *x;
    copy.second = host_facts_option_clone(copy.second);
    return copy;
}
bool u32_slice_pair_option_host_facts_option_pair_equal(const struct u32_slice_pair_option_host_facts_option_pair *a, const struct u32_slice_pair_option_host_facts_option_pair *b) {
    return u32_slice_pair_option_equal(a->first, b->first) && host_facts_option_equal(a->second, b->second);
}
int u32_slice_pair_option_host_facts_option_pair_compare(const struct u32_slice_pair_option_host_facts_option_pair *a, const struct u32_slice_pair_option_host_facts_option_pair *b) {
    int order = u32_slice_pair_option_compare(a->first, b->first);
    return order ? order : host_facts_option_compare(a->second, b->second);
}
struct ticket_state_option ticket_state_option_clone(struct ticket_state_option x) {
    return x;
}
bool ticket_state_option_equal(struct ticket_state_option a, struct ticket_state_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int ticket_state_option_compare(struct ticket_state_option a, struct ticket_state_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
int member_key_order(const void *a, const void *b) {
    return member_key_compare(&(*(const struct member_key *)a), &(*(const struct member_key *)b));
}
static struct resource_rows data_as_book__resources(void *self);
static struct size_list data_as_book__sampled_rows(void *self);
static struct core_data_viewport_sample *data_as_book__viewport_sample_mut(void *self);
static struct size_list data_as_book__surface_rows(void *self);
static struct core_data_terminal_surface_sample_option data_as_book__replace_terminal_surface(void *self, struct core_data_terminal_surface_sample sample);
static struct size_list data_as_book__host_fact_rows(void *self);
static struct page_page_option data_as_book__replace_window_page(void *self, struct page_page_option page);
static const struct host_facts *data_as_book__host_facts(void *self);
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
static void data_as_book__confirm_event(void *self, size_t index, struct core_data_capability cap);
static void data_as_book__subscribed(void *self, size_t index);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
static void data_as_book__connected(void *self, size_t index, uint64_t id);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
static bool data_as_book__has_answer(void *self, size_t index);
#endif
static void data_as_book__forget_answer(void *self, size_t index);
#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
static struct slice_option data_as_book__replace_resolved_locale(void *self, struct slice tag);
#endif
static struct host_facts_option data_as_book__replace_host_facts(void *self, struct host_facts facts);
static struct slice data_as_book__enable_accounts(void *self);
static struct slice_option data_as_book__account_seal(void *self);
static void data_as_book__note_account_answer(void *self, size_t resource, const struct plan_value *value);
static uint64_t data_as_book__next_ticket(void *self);
static void data_as_book__keep_answers_apart(void *self);
static bool data_as_book__heard(void *self);
static struct f64_due_pair_option data_as_book__due(void *self);
static struct size_option data_as_book__step_poll(void *self, size_t index, const struct plan *plan, double now_ms, double nominal, bool live, double cutoff);
static void data_as_book__reschedule_poll(void *self, size_t index, double nominal, double done, double cutoff);
static struct core_data_work_option data_as_book__feed_work(void *self, const struct plan *plan, size_t index);
static bool data_as_book__ask_feed(void *self, size_t index, struct core_data_work_option work, double now, bool (*turn)(void *context, struct capability_record_option, struct capability_record_option *out, struct core_verdict *error), void *turn_context, struct core_verdict *error);
static struct hearing_option data_as_book__feed_hearing(void *self, size_t index, struct u8_list_slice_option_pair_option answer, bool same);
static struct size_option data_as_book__feed_held(void *self);
static bool data_as_book__feed_hides(void *self, size_t index, bool same);
static void data_as_book__feed_heard(void *self, size_t index, struct heard heard, double now);
static bool data_as_book__show_feeds(void *self, bool hidden, bool focused, double now);
static struct core_data_capability_option data_as_book__time_out(void *self, uint64_t ticket, double now, bool running);
static void data_as_book__set_follow(void *self, size_t index, bool armed, double now);
static const struct plan_value *data_as_book__next_outcome(void *self, size_t index);
static const struct plan_value *data_as_book__next_outcome_key(void *self, size_t index);
static void data_as_book__finish_follow(void *self, size_t index, double now);
static bool data_as_book__defer(void *self, size_t index, bool deferred);
static bool data_as_book__sending(void *self);
static size_t data_as_book__waiting(void *self, size_t index);
static size_t data_as_book__binding(void *self, size_t index);
static void data_as_book__bind(void *self, size_t index, size_t binding);
static size_t data_as_book__cell(void *self, size_t index, enum resource_part part);
static bool data_as_book__is_current(void *self, size_t index);
static bool data_as_book__question_current(void *self, size_t index, const struct core_data_question *question);
static struct size_list data_as_book__failure_readers(void *self);
static struct slice_option data_as_book__failure_message(void *self, size_t index);
static const struct core_data_failure *data_as_book__cause(void *self, size_t resource, const struct core_data_question *question);
static bool data_as_book__ask(void *self, size_t index, const struct plan *plan, bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error), struct core_eval_scope *scope, enum demand demand, const struct core_data_question *prior, struct plan_value_option layout, struct core_data_question_option *out, struct trap *error);
static enum ticket_state data_as_book__state(void *self, struct core_data_capability cap);
static struct core_data_target_option data_as_book__target(void *self, struct core_data_capability cap);
static bool data_as_book__is_http(void *self, struct core_data_target target);
static struct plan_value_list_option data_as_book__resource_asked(void *self, size_t index);
static uint32_t data_as_book__reply_type(void *self, const struct plan *plan, struct core_data_target target);
static struct plan_value_core_data_failure_result data_as_book__decode(void *self, const struct plan *plan, struct core_data_target target, struct u8_list body, const struct plan_value *held);
static struct core_data_question data_as_book__member_answer(void *self, size_t family, size_t id, struct plan_value_core_data_failure_result answer, struct core_data_question_option prior);
static struct size_plan_value_map_option data_as_book__indexed_changes(void *self, const struct plan *plan, uint32_t region, struct size_core_data_question_map questions);
static const struct plan_value *data_as_book__aggregate(void *self, size_t family, const struct core_data_question *question);
static bool data_as_book__member_call_write(void *self, size_t index, struct builder *out_);
static const struct plan_value *data_as_book__member_value(void *self, size_t family, size_t id);
static struct core_data_failure data_as_book__body_failure(void *self, const struct plan *plan, struct core_data_target target, struct u8_list body);
static struct issued_list data_as_book__take_calls(void *self);
static struct issued_list data_as_book__take_calls_to(void *self, struct slice source);
static struct issued_http_list data_as_book__take_http(void *self);
static struct u64_list data_as_book__take_cancelled(void *self);
static struct events data_as_book__take_events(void *self);
static bool data_as_book__reserve_failure(void *self, struct core_fault *error);
static struct core_data_target_u64_core_data_failure_triple_list data_as_book__pending_failures(void *self);
static void data_as_book__settled_failures(void *self);
static void data_as_book__spent(void *self, struct core_data_capability cap, struct core_data_failure_option refused, struct unit_slice_option_result outcome);
static bool data_as_book__mutations(void *self, const struct plan *plan, const struct instances_context_plan_value *context_, struct size_slice_pair_list *observing, struct send_list sends, struct u32_plan_value_pair_list *writes, struct size_option head, struct core_data_capability_plan_value_core_data_failure_result_pair_option landed, struct mutation_effects_option *out, struct core_fault *error);
static bool data_as_book__prepare(void *self, const struct plan *plan, struct core_turn *turn, struct size_core_data_question_map questions, struct mutation_effects_option mutations, struct root_reads_option (*reads)(void *context, size_t), void *reads_context, struct any *out, struct core_fault *error);
static void data_as_book__install(void *self, struct any prepared, double now);
static struct u64_u64_map data_as_book__canonical_encode(void *self, bool omit_cached, struct u8_list *out_);

static struct resource_rows data_as_book__resources(void *self) {
    return data_resources(self);
}

static struct size_list data_as_book__sampled_rows(void *self) {
    return data_sampled_rows(self);
}

static struct core_data_viewport_sample *data_as_book__viewport_sample_mut(void *self) {
    return data_viewport_sample_mut(self);
}

static struct size_list data_as_book__surface_rows(void *self) {
    return data_surface_rows(self);
}

static struct core_data_terminal_surface_sample_option data_as_book__replace_terminal_surface(void *self, struct core_data_terminal_surface_sample sample) {
    return data_replace_terminal_surface(self, sample);
}

static struct size_list data_as_book__host_fact_rows(void *self) {
    return data_host_fact_rows(self);
}

static struct page_page_option data_as_book__replace_window_page(void *self, struct page_page_option page) {
    return data_replace_window_page(self, page);
}

static const struct host_facts *data_as_book__host_facts(void *self) {
    return data_host_facts(self);
}

#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
static void data_as_book__confirm_event(void *self, size_t index, struct core_data_capability cap) {
    data_confirm_event(self, index, cap);
}

static void data_as_book__subscribed(void *self, size_t index) {
    data_subscribed(self, index);
}

#endif
#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
static void data_as_book__connected(void *self, size_t index, uint64_t id) {
    data_connected(self, index, id);
}

#endif
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
static bool data_as_book__has_answer(void *self, size_t index) {
    return data_has_answer(self, index);
}

#endif
static void data_as_book__forget_answer(void *self, size_t index) {
    data_forget_answer(self, index);
}

#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
static struct slice_option data_as_book__replace_resolved_locale(void *self, struct slice tag) {
    return data_replace_resolved_locale(self, tag);
}

#endif
static struct host_facts_option data_as_book__replace_host_facts(void *self, struct host_facts facts) {
    return data_replace_host_facts(self, facts);
}

static struct slice data_as_book__enable_accounts(void *self) {
    return data_enable_accounts(self);
}

static struct slice_option data_as_book__account_seal(void *self) {
    return data_account_seal(self);
}

static void data_as_book__note_account_answer(void *self, size_t resource, const struct plan_value *value) {
    data_note_account_answer(self, resource, value);
}

static uint64_t data_as_book__next_ticket(void *self) {
    return data_next_ticket(self);
}

static void data_as_book__keep_answers_apart(void *self) {
    data_keep_answers_apart(self);
}

static bool data_as_book__heard(void *self) {
    return data_heard(self);
}

static struct f64_due_pair_option data_as_book__due(void *self) {
    return data_due(self);
}

static struct size_option data_as_book__step_poll(void *self, size_t index, const struct plan *plan, double now_ms, double nominal, bool live, double cutoff) {
    return data_step_poll(self, index, plan, now_ms, nominal, live, cutoff);
}

static void data_as_book__reschedule_poll(void *self, size_t index, double nominal, double done, double cutoff) {
    data_reschedule_poll(self, index, nominal, done, cutoff);
}

static struct core_data_work_option data_as_book__feed_work(void *self, const struct plan *plan, size_t index) {
    return data_feed_work(self, plan, index);
}

static bool data_as_book__ask_feed(void *self, size_t index, struct core_data_work_option work, double now, bool (*turn)(void *context, struct capability_record_option, struct capability_record_option *out, struct core_verdict *error), void *turn_context, struct core_verdict *error) {
    return data_ask_feed(self, index, work, now, turn, turn_context, error);
}

static struct hearing_option data_as_book__feed_hearing(void *self, size_t index, struct u8_list_slice_option_pair_option answer, bool same) {
    return data_feed_hearing(self, index, answer, same);
}

static struct size_option data_as_book__feed_held(void *self) {
    return data_feed_held(self);
}

static bool data_as_book__feed_hides(void *self, size_t index, bool same) {
    return data_feed_hides(self, index, same);
}

static void data_as_book__feed_heard(void *self, size_t index, struct heard heard, double now) {
    data_feed_heard(self, index, heard, now);
}

static bool data_as_book__show_feeds(void *self, bool hidden, bool focused, double now) {
    return data_show_feeds(self, hidden, focused, now);
}

static struct core_data_capability_option data_as_book__time_out(void *self, uint64_t ticket, double now, bool running) {
    return data_time_out(self, ticket, now, running);
}

static void data_as_book__set_follow(void *self, size_t index, bool armed, double now) {
    data_set_follow(self, index, armed, now);
}

static const struct plan_value *data_as_book__next_outcome(void *self, size_t index) {
    return data_next_outcome(self, index);
}

static const struct plan_value *data_as_book__next_outcome_key(void *self, size_t index) {
    return data_next_outcome_key(self, index);
}

static void data_as_book__finish_follow(void *self, size_t index, double now) {
    data_book_finish_follow(self, index, now);
}

static bool data_as_book__defer(void *self, size_t index, bool deferred) {
    return data_defer(self, index, deferred);
}

static bool data_as_book__sending(void *self) {
    return data_sending(self);
}

static size_t data_as_book__waiting(void *self, size_t index) {
    return data_waiting(self, index);
}

static size_t data_as_book__binding(void *self, size_t index) {
    return data_binding(self, index);
}

static void data_as_book__bind(void *self, size_t index, size_t binding) {
    data_bind(self, index, binding);
}

static size_t data_as_book__cell(void *self, size_t index, enum resource_part part) {
    return data_cell(self, index, part);
}

static bool data_as_book__is_current(void *self, size_t index) {
    return data_is_current(self, index);
}

static bool data_as_book__question_current(void *self, size_t index, const struct core_data_question *question) {
    return data_question_current(self, index, question);
}

static struct size_list data_as_book__failure_readers(void *self) {
    return data_book_failure_readers(self);
}

static struct slice_option data_as_book__failure_message(void *self, size_t index) {
    return data_failure_message(self, index);
}

static const struct core_data_failure *data_as_book__cause(void *self, size_t resource, const struct core_data_question *question) {
    return data_cause(self, resource, question);
}

static bool data_as_book__ask(void *self, size_t index, const struct plan *plan, bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error), struct core_eval_scope *scope, enum demand demand, const struct core_data_question *prior, struct plan_value_option layout, struct core_data_question_option *out, struct trap *error) {
    return data_book_ask(self, index, plan, run, scope, demand, prior, layout, out, error);
}

static enum ticket_state data_as_book__state(void *self, struct core_data_capability cap) {
    return data_state(self, cap);
}

static struct core_data_target_option data_as_book__target(void *self, struct core_data_capability cap) {
    return data_book_target(self, cap);
}

static bool data_as_book__is_http(void *self, struct core_data_target target) {
    return data_is_http(self, target);
}

static struct plan_value_list_option data_as_book__resource_asked(void *self, size_t index) {
    return data_resource_asked(self, index);
}

static uint32_t data_as_book__reply_type(void *self, const struct plan *plan, struct core_data_target target) {
    return data_reply_type(self, plan, target);
}

static struct plan_value_core_data_failure_result data_as_book__decode(void *self, const struct plan *plan, struct core_data_target target, struct u8_list body, const struct plan_value *held) {
    return data_decode(self, plan, target, body, held);
}

static struct core_data_question data_as_book__member_answer(void *self, size_t family, size_t id, struct plan_value_core_data_failure_result answer, struct core_data_question_option prior) {
    return data_member_answer(self, family, id, answer, prior);
}

static struct size_plan_value_map_option data_as_book__indexed_changes(void *self, const struct plan *plan, uint32_t region, struct size_core_data_question_map questions) {
    return data_indexed_changes(self, plan, region, questions);
}

static const struct plan_value *data_as_book__aggregate(void *self, size_t family, const struct core_data_question *question) {
    return data_aggregate(self, family, question);
}

static bool data_as_book__member_call_write(void *self, size_t index, struct builder *out_) {
    return data_member_call_write(self, index, out_);
}

static const struct plan_value *data_as_book__member_value(void *self, size_t family, size_t id) {
    return data_member_value(self, family, id);
}

static struct core_data_failure data_as_book__body_failure(void *self, const struct plan *plan, struct core_data_target target, struct u8_list body) {
    return data_body_failure(self, plan, target, body);
}

static struct issued_list data_as_book__take_calls(void *self) {
    return data_take_calls(self);
}

static struct issued_list data_as_book__take_calls_to(void *self, struct slice source) {
    return data_take_calls_to(self, source);
}

static struct issued_http_list data_as_book__take_http(void *self) {
    return data_take_http(self);
}

static struct u64_list data_as_book__take_cancelled(void *self) {
    return data_take_cancelled(self);
}

static struct events data_as_book__take_events(void *self) {
    return data_take_events(self);
}

static bool data_as_book__reserve_failure(void *self, struct core_fault *error) {
    return data_reserve_failure(self, error);
}

static struct core_data_target_u64_core_data_failure_triple_list data_as_book__pending_failures(void *self) {
    return data_pending_failures(self);
}

static void data_as_book__settled_failures(void *self) {
    data_settled_failures(self);
}

static void data_as_book__spent(void *self, struct core_data_capability cap, struct core_data_failure_option refused, struct unit_slice_option_result outcome) {
    data_spent(self, cap, refused, outcome);
}

static bool data_as_book__mutations(void *self, const struct plan *plan, const struct instances_context_plan_value *context_, struct size_slice_pair_list *observing, struct send_list sends, struct u32_plan_value_pair_list *writes, struct size_option head, struct core_data_capability_plan_value_core_data_failure_result_pair_option landed, struct mutation_effects_option *out, struct core_fault *error) {
    return data_book_mutations(self, plan, context_, observing, sends, writes, head, landed, out, error);
}

static bool data_as_book__prepare(void *self, const struct plan *plan, struct core_turn *turn, struct size_core_data_question_map questions, struct mutation_effects_option mutations, struct root_reads_option (*reads)(void *context, size_t), void *reads_context, struct any *out, struct core_fault *error) {
    return data_book_prepare(self, plan, turn, questions, mutations, reads, reads_context, out, error);
}

static void data_as_book__install(void *self, struct any prepared, double now) {
    data_book_install(self, prepared, now);
}

static struct u64_u64_map data_as_book__canonical_encode(void *self, bool omit_cached, struct u8_list *out_) {
    return data_canonical_encode(self, omit_cached, out_);
}

struct book data_as_book(const struct data *self) {
    return (struct book){
        .self = (void *)self,
        .kind = ANY_DATA,
        .resources = data_as_book__resources,
        .sampled_rows = data_as_book__sampled_rows,
        .viewport_sample_mut = data_as_book__viewport_sample_mut,
        .surface_rows = data_as_book__surface_rows,
        .replace_terminal_surface = data_as_book__replace_terminal_surface,
        .host_fact_rows = data_as_book__host_fact_rows,
        .replace_window_page = data_as_book__replace_window_page,
        .host_facts = data_as_book__host_facts,
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
        .confirm_event = data_as_book__confirm_event,
        .subscribed = data_as_book__subscribed,
#endif
#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
        .connected = data_as_book__connected,
#endif
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
        .has_answer = data_as_book__has_answer,
#endif
        .forget_answer = data_as_book__forget_answer,
#if !EXACT_CORE_PRODUCT || EXACT_LOCALIZED
        .replace_resolved_locale = data_as_book__replace_resolved_locale,
#endif
        .replace_host_facts = data_as_book__replace_host_facts,
        .enable_accounts = data_as_book__enable_accounts,
        .account_seal = data_as_book__account_seal,
        .note_account_answer = data_as_book__note_account_answer,
        .next_ticket = data_as_book__next_ticket,
        .keep_answers_apart = data_as_book__keep_answers_apart,
        .heard = data_as_book__heard,
        .due = data_as_book__due,
        .step_poll = data_as_book__step_poll,
        .reschedule_poll = data_as_book__reschedule_poll,
        .feed_work = data_as_book__feed_work,
        .ask_feed = data_as_book__ask_feed,
        .feed_hearing = data_as_book__feed_hearing,
        .feed_held = data_as_book__feed_held,
        .feed_hides = data_as_book__feed_hides,
        .feed_heard = data_as_book__feed_heard,
        .show_feeds = data_as_book__show_feeds,
        .time_out = data_as_book__time_out,
        .set_follow = data_as_book__set_follow,
        .next_outcome = data_as_book__next_outcome,
        .next_outcome_key = data_as_book__next_outcome_key,
        .finish_follow = data_as_book__finish_follow,
        .defer = data_as_book__defer,
        .sending = data_as_book__sending,
        .waiting = data_as_book__waiting,
        .binding = data_as_book__binding,
        .bind = data_as_book__bind,
        .cell = data_as_book__cell,
        .is_current = data_as_book__is_current,
        .question_current = data_as_book__question_current,
        .failure_readers = data_as_book__failure_readers,
        .failure_message = data_as_book__failure_message,
        .cause = data_as_book__cause,
        .ask = data_as_book__ask,
        .state = data_as_book__state,
        .target = data_as_book__target,
        .is_http = data_as_book__is_http,
        .resource_asked = data_as_book__resource_asked,
        .reply_type = data_as_book__reply_type,
        .decode = data_as_book__decode,
        .member_answer = data_as_book__member_answer,
        .indexed_changes = data_as_book__indexed_changes,
        .aggregate = data_as_book__aggregate,
        .member_call_write = data_as_book__member_call_write,
        .member_value = data_as_book__member_value,
        .body_failure = data_as_book__body_failure,
        .take_calls = data_as_book__take_calls,
        .take_calls_to = data_as_book__take_calls_to,
        .take_http = data_as_book__take_http,
        .take_cancelled = data_as_book__take_cancelled,
        .take_events = data_as_book__take_events,
        .reserve_failure = data_as_book__reserve_failure,
        .pending_failures = data_as_book__pending_failures,
        .settled_failures = data_as_book__settled_failures,
        .spent = data_as_book__spent,
        .mutations = data_as_book__mutations,
        .prepare = data_as_book__prepare,
        .install = data_as_book__install,
        .canonical_encode = data_as_book__canonical_encode,
    };
}

static bool parameters_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error);
static bool parameters_as_core_eval_scope__indexes_derives(void *self);
static struct core_route_routes *parameters_as_core_eval_scope__routes(void *self);
static void parameters_as_core_eval_scope__note_route_reset(void *self);
static struct f64_option parameters_as_core_eval_scope__clock(void *self);
static bool parameters_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error);
static bool parameters_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error);
static bool parameters_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error);
static struct bindings_source_plan_value_list_size_plan_value_map_pair_option parameters_as_core_eval_scope__slot_changes(void *self);
static bool parameters_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool parameters_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
static struct core_eval_step_list_option parameters_as_core_eval_scope__executable(void *self, uint32_t id);
static struct shareable *parameters_as_core_eval_scope__shareable(void *self);
static struct cache_shared *parameters_as_core_eval_scope__values(void *self, struct u32_option region);
static struct u16_option parameters_as_core_eval_scope__cut(void *self, struct u32_option region);
static bool parameters_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool parameters_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool parameters_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool parameters_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool parameters_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error);
static bool parameters_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error);
static bool parameters_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error);
static bool parameters_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool parameters_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool parameters_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error);
static bool parameters_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error);
static bool parameters_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error);
static bool parameters_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error);
static void parameters_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message);
static struct siblings_plan_value_mut_size_set_mut_pair_option parameters_as_core_eval_scope__siblings(void *self);
static struct size_set *parameters_as_core_eval_scope__reads(void *self);

static bool parameters_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error) {
    (void)self;
    (void)plan;
    (void)derive;
    (void)pc;
    (void)depth;
    (void)error;
    *out = (struct plan_value_option){};
    return true;
}

static bool parameters_as_core_eval_scope__indexes_derives(void *self) {
    (void)self;
    return false;
}

static struct core_route_routes *parameters_as_core_eval_scope__routes(void *self) {
    return parameters_routes(self);
}

static void parameters_as_core_eval_scope__note_route_reset(void *self) {
    (void)self;
}

static struct f64_option parameters_as_core_eval_scope__clock(void *self) {
    return parameters_clock(self);
}

static bool parameters_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)op;
    (void)args;
    (void)out;
    *error = (struct trap){TRAP_MISSING_CAPABILITY, .missing_capability = {.pc = pc, .capability = TEXT("geometry")}};
    return false;
}

static bool parameters_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error) {
    (void)self;
    (void)entry;
    (void)out;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
    return false;
}

static bool parameters_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error) {
    return parameters_slot(self, slot, pc, out, error);
}

static struct bindings_source_plan_value_list_size_plan_value_map_pair_option parameters_as_core_eval_scope__slot_changes(void *self) {
    (void)self;
    return (struct bindings_source_plan_value_list_size_plan_value_map_pair_option){};
}

static bool parameters_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return parameters_derive(self, index, pc, out, error);
}

static bool parameters_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error) {
    return parameters_resource(self, index, part, pc, out, error);
}

static struct core_eval_step_list_option parameters_as_core_eval_scope__executable(void *self, uint32_t id) {
    return parameters_executable(self, id);
}

static struct shareable *parameters_as_core_eval_scope__shareable(void *self) {
    (void)self;
    return nullptr;
}

static struct cache_shared *parameters_as_core_eval_scope__values(void *self, struct u32_option region) {
    (void)self;
    (void)region;
    return nullptr;
}

static struct u16_option parameters_as_core_eval_scope__cut(void *self, struct u32_option region) {
    return parameters_cut(self, region);
}

static bool parameters_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return parameters_param(self, index, pc, out, error);
}

static bool parameters_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)out;
    *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = depth}};
    return false;
}

static bool parameters_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)out;
    *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = depth}};
    return false;
}

static bool parameters_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)out;
    *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = depth}};
    return false;
}

static bool parameters_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error) {
    (void)self;
    (void)arg2;
    *error = (struct trap){TRAP_WRITE_NOT_DECLARED, .write_not_declared = {.pc = pc, .slot = slot}};
    return false;
}

static bool parameters_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error) {
    (void)self;
    (void)resource;
    (void)demand;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool parameters_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error) {
    return parameters_mutation(self, index, failed, pc, out, error);
}

static bool parameters_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return parameters_resource_failure(self, index, pc, out, error);
}

static bool parameters_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return parameters_mutation_failure(self, index, pc, out, error);
}

static bool parameters_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)index;
    (void)source;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool parameters_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error) {
    (void)self;
    (void)key;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool parameters_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)name;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool parameters_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)prop;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static void parameters_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message) {
    (void)self;
    (void)intent;
    (void)message;
}

static struct siblings_plan_value_mut_size_set_mut_pair_option parameters_as_core_eval_scope__siblings(void *self) {
    (void)self;
    return (struct siblings_plan_value_mut_size_set_mut_pair_option){};
}

static struct size_set *parameters_as_core_eval_scope__reads(void *self) {
    (void)self;
    return nullptr;
}

struct core_eval_scope parameters_as_core_eval_scope(const struct parameters *self) {
    return (struct core_eval_scope){
        .self = (void *)self,
        .component_prop = parameters_as_core_eval_scope__component_prop,
        .indexes_derives = parameters_as_core_eval_scope__indexes_derives,
        .routes = parameters_as_core_eval_scope__routes,
        .note_route_reset = parameters_as_core_eval_scope__note_route_reset,
        .clock = parameters_as_core_eval_scope__clock,
        .geometry = parameters_as_core_eval_scope__geometry,
        .enter_visit = parameters_as_core_eval_scope__enter_visit,
        .slot = parameters_as_core_eval_scope__slot,
        .slot_changes = parameters_as_core_eval_scope__slot_changes,
        .derive = parameters_as_core_eval_scope__derive,
        .resource = parameters_as_core_eval_scope__resource,
        .executable = parameters_as_core_eval_scope__executable,
        .shareable = parameters_as_core_eval_scope__shareable,
        .values = parameters_as_core_eval_scope__values,
        .cut = parameters_as_core_eval_scope__cut,
        .param = parameters_as_core_eval_scope__param,
        .index = parameters_as_core_eval_scope__index,
        .bound = parameters_as_core_eval_scope__bound,
        .item = parameters_as_core_eval_scope__item,
        .store = parameters_as_core_eval_scope__store,
        .demand = parameters_as_core_eval_scope__demand,
        .mutation = parameters_as_core_eval_scope__mutation,
        .resource_failure = parameters_as_core_eval_scope__resource_failure,
        .mutation_failure = parameters_as_core_eval_scope__mutation_failure,
        .send = parameters_as_core_eval_scope__send,
        .send_key = parameters_as_core_eval_scope__send_key,
        .command = parameters_as_core_eval_scope__command,
        .call_action_prop = parameters_as_core_eval_scope__call_action_prop,
        .refuse = parameters_as_core_eval_scope__refuse,
        .siblings = parameters_as_core_eval_scope__siblings,
        .reads = parameters_as_core_eval_scope__reads,
    };
}
