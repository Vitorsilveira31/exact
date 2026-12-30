// Copies, equality and order of the types of seam.h.
#include "seam.h"

struct encoding encoding_clone(const struct encoding *x) {
    return *x;
}
bool encoding_equal(const struct encoding *a, const struct encoding *b) {
    return slice_equal(a->media_type, b->media_type) && f64_option_equal(a->quality, b->quality);
}
int encoding_compare(const struct encoding *a, const struct encoding *b) {
    int order = slice_compare(a->media_type, b->media_type);
    return order ? order : f64_option_compare(a->quality, b->quality);
}
struct capture_job capture_job_clone(const struct capture_job *x) {
    struct capture_job copy = *x;
    copy.first = SHARE(copy.first);
    copy.second = SHARE(copy.second);
    return copy;
}
int capture_job_compare(const struct capture_job *a, const struct capture_job *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : capture_state_compare(a->first, b->first));
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : 0);
}
struct capture_job_option capture_job_option_clone(struct capture_job_option x) {
    struct capture_job_option copy = x;
    if (copy.some) copy.value = capture_job_clone(&copy.value);
    return copy;
}
bool capture_job_option_equal(struct capture_job_option a, struct capture_job_option b) {
    return a.some == b.some && (!a.some || capture_job_equal(&a.value, &b.value));
}
int capture_job_option_compare(struct capture_job_option a, struct capture_job_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return capture_job_compare(&a.value, &b.value);
}
struct canvas_capture canvas_capture_clone(const struct canvas_capture *x) {
    struct canvas_capture copy = *x;
    copy.job = capture_job_option_clone(copy.job);
    return copy;
}
bool canvas_capture_equal(const struct canvas_capture *a, const struct canvas_capture *b) {
    return a->view == b->view && a->lifetime == b->lifetime && a->generation == b->generation && a->sequence == b->sequence && capture_job_option_equal(a->job, b->job) && slice_equal(a->path, b->path) && a->width == b->width && a->height == b->height && a->scale == b->scale && encoding_equal(&a->encoding, &b->encoding);
}
int canvas_capture_compare(const struct canvas_capture *a, const struct canvas_capture *b) {
    int order = (a->view > b->view) - (a->view < b->view);
    if (!order) order = (a->lifetime > b->lifetime) - (a->lifetime < b->lifetime);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->sequence > b->sequence) - (a->sequence < b->sequence);
    if (!order) order = capture_job_option_compare(a->job, b->job);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    if (!order) order = (a->scale > b->scale) - (a->scale < b->scale);
    return order ? order : encoding_compare(&a->encoding, &b->encoding);
}
struct surface_outcome surface_outcome_clone(const struct surface_outcome *x) {
    struct surface_outcome copy = *x;
    switch (copy.kind) {
    case SURFACE_OUTCOME_CAPTURED:
        copy.captured = u8_list_clone(copy.captured);
        break;
    default:
        break;
    }
    return copy;
}
bool surface_outcome_equal(const struct surface_outcome *a, const struct surface_outcome *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SURFACE_OUTCOME_CAPTURED:
        return u8_list_equal(a->captured, b->captured);
    default:
        return true;
    }
}
int surface_outcome_compare(const struct surface_outcome *a, const struct surface_outcome *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SURFACE_OUTCOME_CAPTURED: {
        return u8_list_compare(a->captured, b->captured);
    }
    default:
        return 0;
    }
}
struct response response_clone(const struct response *x) {
    struct response copy = *x;
    copy.headers = slice_slice_pair_list_clone(copy.headers);
    copy.body = u8_list_clone(copy.body);
    return copy;
}
bool response_equal(const struct response *a, const struct response *b) {
    return a->status == b->status && slice_slice_pair_list_equal(a->headers, b->headers) && u8_list_equal(a->body, b->body);
}
int response_compare(const struct response *a, const struct response *b) {
    int order = (a->status > b->status) - (a->status < b->status);
    if (!order) order = slice_slice_pair_list_compare(a->headers, b->headers);
    return order ? order : u8_list_compare(a->body, b->body);
}
struct request_message request_message_clone(const struct request_message *x) {
    struct request_message copy = *x;
    copy.binary = u8_list_option_clone(copy.binary);
    return copy;
}
bool request_message_equal(const struct request_message *a, const struct request_message *b) {
    return slice_equal(a->event, b->event) && slice_equal(a->id, b->id) && slice_equal(a->data, b->data) && a->coalesced == b->coalesced && slice_equal(a->protocol, b->protocol) && u8_list_option_equal(a->binary, b->binary);
}
int request_message_compare(const struct request_message *a, const struct request_message *b) {
    int order = slice_compare(a->event, b->event);
    if (!order) order = slice_compare(a->id, b->id);
    if (!order) order = slice_compare(a->data, b->data);
    if (!order) order = (a->coalesced > b->coalesced) - (a->coalesced < b->coalesced);
    if (!order) order = slice_compare(a->protocol, b->protocol);
    return order ? order : u8_list_option_compare(a->binary, b->binary);
}
struct request_message_list request_message_list_clone(struct request_message_list x) {
    struct request_message_list copy = COPY(x);
    EACH (item, copy) *item = request_message_clone(item);
    return copy;
}
bool request_message_list_equal(struct request_message_list a, struct request_message_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(request_message_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int request_message_list_compare(struct request_message_list a, struct request_message_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = request_message_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct request_outcome request_outcome_clone(const struct request_outcome *x) {
    struct request_outcome copy = *x;
    switch (copy.kind) {
    case REQUEST_OUTCOME_STORAGE:
        copy.storage = u8_list_clone(copy.storage);
        break;
    case REQUEST_OUTCOME_SURFACE:
        copy.surface = surface_outcome_clone(&copy.surface);
        break;
    case REQUEST_OUTCOME_RESPONSE:
        copy.response = response_clone(&copy.response);
        break;
    case REQUEST_OUTCOME_MESSAGE:
        copy.message = request_message_clone(&copy.message);
        break;
    case REQUEST_OUTCOME_MESSAGES:
        copy.messages = request_message_list_clone(copy.messages);
        break;
    default:
        break;
    }
    return copy;
}
bool request_outcome_equal(const struct request_outcome *a, const struct request_outcome *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REQUEST_OUTCOME_STORAGE:
        return u8_list_equal(a->storage, b->storage);
    case REQUEST_OUTCOME_SURFACE:
        return surface_outcome_equal(&a->surface, &b->surface);
    case REQUEST_OUTCOME_RESPONSE:
        return response_equal(&a->response, &b->response);
    case REQUEST_OUTCOME_MESSAGE:
        return request_message_equal(&a->message, &b->message);
    case REQUEST_OUTCOME_MESSAGES:
        return request_message_list_equal(a->messages, b->messages);
    case REQUEST_OUTCOME_CLOSED:
        return a->closed.code == b->closed.code && slice_equal(a->closed.reason, b->closed.reason) && a->closed.was_clean == b->closed.was_clean;
    case REQUEST_OUTCOME_FAILED:
        return a->failed.kind == b->failed.kind && slice_equal(a->failed.message, b->failed.message);
    default:
        return true;
    }
}
int request_outcome_compare(const struct request_outcome *a, const struct request_outcome *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REQUEST_OUTCOME_STORAGE: {
        return u8_list_compare(a->storage, b->storage);
    }
    case REQUEST_OUTCOME_SURFACE: {
        return surface_outcome_compare(&a->surface, &b->surface);
    }
    case REQUEST_OUTCOME_RESPONSE: {
        return response_compare(&a->response, &b->response);
    }
    case REQUEST_OUTCOME_MESSAGE: {
        return request_message_compare(&a->message, &b->message);
    }
    case REQUEST_OUTCOME_MESSAGES: {
        return request_message_list_compare(a->messages, b->messages);
    }
    case REQUEST_OUTCOME_CLOSED: {
        int order = (a->closed.code > b->closed.code) - (a->closed.code < b->closed.code);
        if (!order) order = slice_compare(a->closed.reason, b->closed.reason);
        return order ? order : (a->closed.was_clean > b->closed.was_clean) - (a->closed.was_clean < b->closed.was_clean);
    }
    case REQUEST_OUTCOME_FAILED: {
        int order = (a->failed.kind > b->failed.kind) - (a->failed.kind < b->failed.kind);
        return order ? order : slice_compare(a->failed.message, b->failed.message);
    }
    default:
        return 0;
    }
}
struct canvas_capture_request_outcome_result canvas_capture_request_outcome_result_clone(const struct canvas_capture_request_outcome_result *x) {
    struct canvas_capture_request_outcome_result copy = *x;
    if (copy.ok) copy.value = canvas_capture_clone(&copy.value);
    if (!copy.ok) copy.error = request_outcome_clone(&copy.error);
    return copy;
}
bool canvas_capture_request_outcome_result_equal(const struct canvas_capture_request_outcome_result *a, const struct canvas_capture_request_outcome_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? canvas_capture_equal(&a->value, &b->value) : request_outcome_equal(&a->error, &b->error);
}
int canvas_capture_request_outcome_result_compare(const struct canvas_capture_request_outcome_result *a, const struct canvas_capture_request_outcome_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? canvas_capture_compare(&a->value, &b->value) : request_outcome_compare(&a->error, &b->error);
}
struct canvas_capture_request_outcome_result_option canvas_capture_request_outcome_result_option_clone(struct canvas_capture_request_outcome_result_option x) {
    struct canvas_capture_request_outcome_result_option copy = x;
    if (copy.some) copy.value = canvas_capture_request_outcome_result_clone(&copy.value);
    return copy;
}
bool canvas_capture_request_outcome_result_option_equal(struct canvas_capture_request_outcome_result_option a, struct canvas_capture_request_outcome_result_option b) {
    return a.some == b.some && (!a.some || canvas_capture_request_outcome_result_equal(&a.value, &b.value));
}
int canvas_capture_request_outcome_result_option_compare(struct canvas_capture_request_outcome_result_option a, struct canvas_capture_request_outcome_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return canvas_capture_request_outcome_result_compare(&a.value, &b.value);
}
struct capture_state capture_state_clone(const struct capture_state *x) {
    struct capture_state copy = *x;
    switch (copy.kind) {
    case CAPTURE_STATE_PENDING:
        copy.pending.result = canvas_capture_request_outcome_result_option_clone(copy.pending.result);
        break;
    default:
        break;
    }
    return copy;
}
bool capture_state_equal(const struct capture_state *a, const struct capture_state *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CAPTURE_STATE_PENDING:
        return u32_u64_u64_triple_option_equal(a->pending.target, b->pending.target) && canvas_capture_request_outcome_result_option_equal(a->pending.result, b->pending.result);
    default:
        return true;
    }
}
int capture_state_compare(const struct capture_state *a, const struct capture_state *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CAPTURE_STATE_PENDING: {
        int order = u32_u64_u64_triple_option_compare(a->pending.target, b->pending.target);
        return order ? order : canvas_capture_request_outcome_result_option_compare(a->pending.result, b->pending.result);
    }
    default:
        return 0;
    }
}
struct grants grants_clone(const struct grants *x) {
    struct grants copy = *x;
    copy.lines = slice_list_clone(copy.lines);
    return copy;
}
bool grants_equal(const struct grants *a, const struct grants *b) {
    return slice_list_equal(a->lines, b->lines);
}
int grants_compare(const struct grants *a, const struct grants *b) {
    return slice_list_compare(a->lines, b->lines);
}
struct module_instance module_instance_clone(const struct module_instance *x) {
    struct module_instance copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int module_instance_compare(const struct module_instance *a, const struct module_instance *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : slice_option_compare((*a->value), (*b->value)));
}
struct module_instance module_instance_default(void) {
    return (struct module_instance){.value = BOX((struct slice_option){})};
}
struct data_error data_error_clone(const struct data_error *x) {
    return *x;
}
bool data_error_equal(const struct data_error *a, const struct data_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DATA_ERROR_UNKNOWN_SOURCE:
        return slice_equal(a->unknown_source, b->unknown_source);
    case DATA_ERROR_BAD_ARGUMENTS:
        return slice_equal(a->bad_arguments, b->bad_arguments);
    case DATA_ERROR_UNAVAILABLE:
        return slice_equal(a->unavailable, b->unavailable);
    case DATA_ERROR_DEFERRED_AT_BAKE:
        return slice_equal(a->deferred_at_bake.message, b->deferred_at_bake.message) && a->deferred_at_bake.warning == b->deferred_at_bake.warning;
    case DATA_ERROR_INTERFACE:
        return slice_equal(a->interface, b->interface);
    case DATA_ERROR_FAILED:
        return a->failed.first == b->failed.first && slice_equal(a->failed.second, b->failed.second) && slice_equal(a->failed.third, b->failed.third);
    case DATA_ERROR_OVERRUN:
        return slice_equal(a->overrun, b->overrun);
    default:
        return true;
    }
}
int data_error_compare(const struct data_error *a, const struct data_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DATA_ERROR_UNKNOWN_SOURCE: {
        return slice_compare(a->unknown_source, b->unknown_source);
    }
    case DATA_ERROR_BAD_ARGUMENTS: {
        return slice_compare(a->bad_arguments, b->bad_arguments);
    }
    case DATA_ERROR_UNAVAILABLE: {
        return slice_compare(a->unavailable, b->unavailable);
    }
    case DATA_ERROR_DEFERRED_AT_BAKE: {
        int order = slice_compare(a->deferred_at_bake.message, b->deferred_at_bake.message);
        return order ? order : (a->deferred_at_bake.warning > b->deferred_at_bake.warning) - (a->deferred_at_bake.warning < b->deferred_at_bake.warning);
    }
    case DATA_ERROR_INTERFACE: {
        return slice_compare(a->interface, b->interface);
    }
    case DATA_ERROR_FAILED: {
        int order = (a->failed.first > b->failed.first) - (a->failed.first < b->failed.first);
        if (!order) order = slice_compare(a->failed.second, b->failed.second);
        return order ? order : slice_compare(a->failed.third, b->failed.third);
    }
    case DATA_ERROR_OVERRUN: {
        return slice_compare(a->overrun, b->overrun);
    }
    default:
        return 0;
    }
}
struct scope_reader scope_reader_clone(struct scope_reader x) {
    return x;
}
int scope_reader_compare(struct scope_reader a, struct scope_reader b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SCOPE_READER_STRICT: {
        return 0;
    }
    default:
        return 0;
    }
}
struct failure_code_x6 failure_code_x6_clone(const struct failure_code_x6 *x) {
    return *x;
}
bool failure_code_x6_equal(const struct failure_code_x6 *a, const struct failure_code_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int failure_code_x6_compare(const struct failure_code_x6 *a, const struct failure_code_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct failure_code_list failure_code_list_clone(struct failure_code_list x) {
    struct failure_code_list copy = COPY(x);
    return copy;
}
bool failure_code_list_equal(struct failure_code_list a, struct failure_code_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int failure_code_list_compare(struct failure_code_list a, struct failure_code_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
