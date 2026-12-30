// Copies, equality and order of the types of apple.h.
#include "apple.h"

struct command command_clone(const struct command *x) {
    return *x;
}
bool command_equal(const struct command *a, const struct command *b) {
    return a->op == b->op && f64_x6_equal(&a->operands, &b->operands);
}
int command_compare(const struct command *a, const struct command *b) {
    int order = (a->op > b->op) - (a->op < b->op);
    return order ? order : f64_x6_compare(&a->operands, &b->operands);
}
struct canvas_wake canvas_wake_clone(const struct canvas_wake *x) {
    return *x;
}
bool canvas_wake_equal(const struct canvas_wake *a, const struct canvas_wake *b) {
    return a->context == b->context && a->signal == b->signal && a->release == b->release;
}
int canvas_wake_compare(const struct canvas_wake *a, const struct canvas_wake *b) {
    int order = (a->context > b->context) - (a->context < b->context);
    if (!order) order = 0;
    return order ? order : 0;
}
struct session_drawing session_drawing_clone(const struct session_drawing *x) {
    struct session_drawing copy = *x;
    copy.retirements = u64_list_clone(copy.retirements);
    copy.acknowledgement = acknowledgement_canvas_acknowledgement_pair_option_clone(copy.acknowledgement);
    return copy;
}
bool session_drawing_equal(const struct session_drawing *a, const struct session_drawing *b) {
    return a->worker == b->worker
        && a->replies == b->replies
        && u64_list_equal(a->retirements, b->retirements)
        && acknowledgement_canvas_acknowledgement_pair_option_equal(a->acknowledgement, b->acknowledgement)
#if EXACT_CANVAS_MEASURE
        && size_x5_equal(&a->work, &b->work)
#endif
        ;
}
int session_drawing_compare(const struct session_drawing *a, const struct session_drawing *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = u64_list_compare(a->retirements, b->retirements);
    if (!order) order = acknowledgement_canvas_acknowledgement_pair_option_compare(a->acknowledgement, b->acknowledgement);
#if EXACT_CANVAS_MEASURE
    if (!order) order = size_x5_compare(&a->work, &b->work);
#endif
    return order;
}
struct row_info row_info_clone(const struct row_info *x) {
    return *x;
}
bool row_info_equal(const struct row_info *a, const struct row_info *b) {
    return a->node == b->node && a->generation == b->generation && a->x == b->x && a->y == b->y && a->width == b->width && a->height == b->height && a->scale == b->scale && a->reset == b->reset;
}
int row_info_compare(const struct row_info *a, const struct row_info *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->x > b->x) - (a->x < b->x);
    if (!order) order = (a->y > b->y) - (a->y < b->y);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    if (!order) order = (a->scale > b->scale) - (a->scale < b->scale);
    return order ? order : (a->reset > b->reset) - (a->reset < b->reset);
}
struct command_list command_list_clone(struct command_list x) {
    struct command_list copy = COPY(x);
    return copy;
}
bool command_list_equal(struct command_list a, struct command_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(command_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int command_list_compare(struct command_list a, struct command_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = command_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct row row_clone(const struct row *x) {
    struct row copy = *x;
    copy.commands = command_list_clone(copy.commands);
    return copy;
}
bool row_equal(const struct row *a, const struct row *b) {
    return row_info_equal(&a->meta, &b->meta) && command_list_equal(a->commands, b->commands) && slice_equal(a->error, b->error);
}
int row_compare(const struct row *a, const struct row *b) {
    int order = row_info_compare(&a->meta, &b->meta);
    if (!order) order = command_list_compare(a->commands, b->commands);
    return order ? order : slice_compare(a->error, b->error);
}
struct row_list row_list_clone(struct row_list x) {
    struct row_list copy = COPY(x);
    EACH (item, copy) *item = row_clone(item);
    return copy;
}
bool row_list_equal(struct row_list a, struct row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int row_list_compare(struct row_list a, struct row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct frame frame_clone(const struct frame *x) {
    struct frame copy = *x;
    copy.scene = scene_revision_clone(&copy.scene);
    copy.rows = row_list_clone(copy.rows);
    return copy;
}
bool frame_equal(const struct frame *a, const struct frame *b) {
    return scene_revision_equal(&a->scene, &b->scene) && row_list_equal(a->rows, b->rows) && a->drawing_only == b->drawing_only;
}
int frame_compare(const struct frame *a, const struct frame *b) {
    int order = scene_revision_compare(&a->scene, &b->scene);
    if (!order) order = row_list_compare(a->rows, b->rows);
    return order ? order : (a->drawing_only > b->drawing_only) - (a->drawing_only < b->drawing_only);
}
struct inset_readers inset_readers_clone(struct inset_readers x) {
    return x;
}
bool inset_readers_equal(struct inset_readers a, struct inset_readers b) {
    return a.routed == b.routed && a.controller == b.controller && a.regions == b.regions && a.padding == b.padding && a.scroll_credit == b.scroll_credit && a.dynamic_padding == b.dynamic_padding && a.reserved == b.reserved && a.keyboard == b.keyboard;
}
int inset_readers_compare(struct inset_readers a, struct inset_readers b) {
    int order = (a.routed > b.routed) - (a.routed < b.routed);
    if (!order) order = (a.controller > b.controller) - (a.controller < b.controller);
    if (!order) order = (a.regions > b.regions) - (a.regions < b.regions);
    if (!order) order = (a.padding > b.padding) - (a.padding < b.padding);
    if (!order) order = (a.scroll_credit > b.scroll_credit) - (a.scroll_credit < b.scroll_credit);
    if (!order) order = (a.dynamic_padding > b.dynamic_padding) - (a.dynamic_padding < b.dynamic_padding);
    if (!order) order = (a.reserved > b.reserved) - (a.reserved < b.reserved);
    return order ? order : (a.keyboard > b.keyboard) - (a.keyboard < b.keyboard);
}
struct scope scope_clone(const struct scope *x) {
    struct scope copy = *x;
    copy.generation = SHARE(copy.generation);
    return copy;
}
bool scope_equal(const struct scope *a, const struct scope *b) {
    return a->epoch == b->epoch
        && (a->generation == b->generation || (a->generation && b->generation && (*a->generation) == (*b->generation)))
#if EXACT_APP_HTTP
        && a->http == b->http
#endif
        ;
}
int scope_compare(const struct scope *a, const struct scope *b) {
    int order = 0;
    if (!order) order = (a->epoch > b->epoch) - (a->epoch < b->epoch);
    if (!order) order = (!a->generation || !b->generation ? !!a->generation - !!b->generation : ((*a->generation) > (*b->generation)) - ((*a->generation) < (*b->generation)));
#if EXACT_APP_HTTP
    if (!order) order = 0;
#endif
    return order;
}
struct scope scope_default(void) {
    return (struct scope){.generation = BOX((uint64_t)0)};
}
struct lease lease_clone(const struct lease *x) {
    struct lease copy = *x;
    copy.first = scope_clone(&copy.first);
    return copy;
}
bool lease_equal(const struct lease *a, const struct lease *b) {
    return scope_equal(&a->first, &b->first) && a->second == b->second;
}
int lease_compare(const struct lease *a, const struct lease *b) {
    int order = scope_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct lease_option lease_option_clone(struct lease_option x) {
    struct lease_option copy = x;
    if (copy.some) copy.value = lease_clone(&copy.value);
    return copy;
}
bool lease_option_equal(struct lease_option a, struct lease_option b) {
    return a.some == b.some && (!a.some || lease_equal(&a.value, &b.value));
}
int lease_option_compare(struct lease_option a, struct lease_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lease_compare(&a.value, &b.value);
}
struct app_modules_completion app_modules_completion_clone(const struct app_modules_completion *x) {
    struct app_modules_completion copy = *x;
#if APPLE_SESSION_DATA_ACTOR
    copy.actor = lease_option_clone(copy.actor);
#endif
    return copy;
}
bool app_modules_completion_equal(const struct app_modules_completion *a, const struct app_modules_completion *b) {
    return true
#if APPLE_SESSION_DATA_ACTOR
        && lease_option_equal(a->actor, b->actor)
#endif
        && a->send == b->send;
}
int app_modules_completion_compare(const struct app_modules_completion *a, const struct app_modules_completion *b) {
    int order = 0;
#if APPLE_SESSION_DATA_ACTOR
    if (!order) order = lease_option_compare(a->actor, b->actor);
#endif
    if (!order) order = 0;
    return order;
}
struct app_modules_nested_data_capability app_modules_nested_data_capability_clone(const struct app_modules_nested_data_capability *x) {
    struct app_modules_nested_data_capability copy = *x;
    copy.complete = app_modules_completion_clone(&copy.complete);
    return copy;
}
bool app_modules_nested_data_capability_equal(const struct app_modules_nested_data_capability *a, const struct app_modules_nested_data_capability *b) {
    return data_capability_equal(&a->capability, &b->capability) && a->request == b->request && app_modules_completion_equal(&a->complete, &b->complete);
}
int app_modules_nested_data_capability_compare(const struct app_modules_nested_data_capability *a, const struct app_modules_nested_data_capability *b) {
    int order = data_capability_compare(&a->capability, &b->capability);
    if (!order) order = 0;
    return order ? order : app_modules_completion_compare(&a->complete, &b->complete);
}
struct app_modules_nested_drawing_capability app_modules_nested_drawing_capability_clone(const struct app_modules_nested_drawing_capability *x) {
    struct app_modules_nested_drawing_capability copy = *x;
    copy.capability = drawing_capability_clone(&copy.capability);
    copy.complete = app_modules_completion_clone(&copy.complete);
    return copy;
}
bool app_modules_nested_drawing_capability_equal(const struct app_modules_nested_drawing_capability *a, const struct app_modules_nested_drawing_capability *b) {
    return drawing_capability_equal(&a->capability, &b->capability) && a->request == b->request && app_modules_completion_equal(&a->complete, &b->complete);
}
int app_modules_nested_drawing_capability_compare(const struct app_modules_nested_drawing_capability *a, const struct app_modules_nested_drawing_capability *b) {
    int order = drawing_capability_compare(&a->capability, &b->capability);
    if (!order) order = 0;
    return order ? order : app_modules_completion_compare(&a->complete, &b->complete);
}
struct app_modules_completion_option app_modules_completion_option_clone(struct app_modules_completion_option x) {
    struct app_modules_completion_option copy = x;
    if (copy.some) copy.value = app_modules_completion_clone(&copy.value);
    return copy;
}
bool app_modules_completion_option_equal(struct app_modules_completion_option a, struct app_modules_completion_option b) {
    return a.some == b.some && (!a.some || app_modules_completion_equal(&a.value, &b.value));
}
int app_modules_completion_option_compare(struct app_modules_completion_option a, struct app_modules_completion_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return app_modules_completion_compare(&a.value, &b.value);
}
struct app_modules_live_data_capability app_modules_live_data_capability_clone(const struct app_modules_live_data_capability *x) {
    struct app_modules_live_data_capability copy = *x;
    copy.shape = js_value_shape_clone(&copy.shape);
    copy.complete = app_modules_completion_option_clone(copy.complete);
    return copy;
}
bool app_modules_live_data_capability_equal(const struct app_modules_live_data_capability *a, const struct app_modules_live_data_capability *b) {
    return data_capability_equal(&a->capability, &b->capability) && js_value_shape_equal(&a->shape, &b->shape) && a->sequence == b->sequence && a->stream == b->stream && app_modules_completion_option_equal(a->complete, b->complete);
}
int app_modules_live_data_capability_compare(const struct app_modules_live_data_capability *a, const struct app_modules_live_data_capability *b) {
    int order = data_capability_compare(&a->capability, &b->capability);
    if (!order) order = js_value_shape_compare(&a->shape, &b->shape);
    if (!order) order = (a->sequence > b->sequence) - (a->sequence < b->sequence);
    if (!order) order = (a->stream > b->stream) - (a->stream < b->stream);
    return order ? order : app_modules_completion_option_compare(a->complete, b->complete);
}
struct app_modules_live_drawing_capability app_modules_live_drawing_capability_clone(const struct app_modules_live_drawing_capability *x) {
    struct app_modules_live_drawing_capability copy = *x;
    copy.capability = drawing_capability_clone(&copy.capability);
    copy.shape = js_value_shape_clone(&copy.shape);
    copy.complete = app_modules_completion_option_clone(copy.complete);
    return copy;
}
bool app_modules_live_drawing_capability_equal(const struct app_modules_live_drawing_capability *a, const struct app_modules_live_drawing_capability *b) {
    return drawing_capability_equal(&a->capability, &b->capability) && js_value_shape_equal(&a->shape, &b->shape) && a->sequence == b->sequence && a->stream == b->stream && app_modules_completion_option_equal(a->complete, b->complete);
}
int app_modules_live_drawing_capability_compare(const struct app_modules_live_drawing_capability *a, const struct app_modules_live_drawing_capability *b) {
    int order = drawing_capability_compare(&a->capability, &b->capability);
    if (!order) order = js_value_shape_compare(&a->shape, &b->shape);
    if (!order) order = (a->sequence > b->sequence) - (a->sequence < b->sequence);
    if (!order) order = (a->stream > b->stream) - (a->stream < b->stream);
    return order ? order : app_modules_completion_option_compare(a->complete, b->complete);
}
struct app_modules_nested_data_capability_list app_modules_nested_data_capability_list_clone(struct app_modules_nested_data_capability_list x) {
    struct app_modules_nested_data_capability_list copy = COPY(x);
    EACH (item, copy) *item = app_modules_nested_data_capability_clone(item);
    return copy;
}
bool app_modules_nested_data_capability_list_equal(struct app_modules_nested_data_capability_list a, struct app_modules_nested_data_capability_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(app_modules_nested_data_capability_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int app_modules_nested_data_capability_list_compare(struct app_modules_nested_data_capability_list a, struct app_modules_nested_data_capability_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = app_modules_nested_data_capability_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_app_modules_live_data_capability_map u64_app_modules_live_data_capability_map_clone(struct u64_app_modules_live_data_capability_map x) {
    struct u64_app_modules_live_data_capability_map copy = COPY(x);
    EACH (item, copy) {
        item->value = app_modules_live_data_capability_clone(&item->value);
    }
    return copy;
}
bool u64_app_modules_live_data_capability_map_equal(struct u64_app_modules_live_data_capability_map a, struct u64_app_modules_live_data_capability_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && app_modules_live_data_capability_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_app_modules_live_data_capability_map_compare(struct u64_app_modules_live_data_capability_map a, struct u64_app_modules_live_data_capability_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = app_modules_live_data_capability_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct app_modules_pending_data_capability app_modules_pending_data_capability_clone(const struct app_modules_pending_data_capability *x) {
    struct app_modules_pending_data_capability copy = *x;
#if APPLE_SESSION_IBEX_CARRIER
    copy.inbox = app_modules_nested_data_capability_list_clone(copy.inbox);
#endif
    copy.ordinary = api_call_data_capability_list_clone(copy.ordinary);
    copy.live = u64_app_modules_live_data_capability_map_clone(copy.live);
    return copy;
}
bool app_modules_pending_data_capability_equal(const struct app_modules_pending_data_capability *a, const struct app_modules_pending_data_capability *b) {
    return a->next == b->next
#if APPLE_SESSION_IBEX_CARRIER
        && app_modules_nested_data_capability_list_equal(a->inbox, b->inbox)
#endif
        && api_call_data_capability_list_equal(a->ordinary, b->ordinary)
        && u64_app_modules_live_data_capability_map_equal(a->live, b->live);
}
int app_modules_pending_data_capability_compare(const struct app_modules_pending_data_capability *a, const struct app_modules_pending_data_capability *b) {
    int order = 0;
    if (!order) order = (a->next > b->next) - (a->next < b->next);
#if APPLE_SESSION_IBEX_CARRIER
    if (!order) order = app_modules_nested_data_capability_list_compare(a->inbox, b->inbox);
#endif
    if (!order) order = api_call_data_capability_list_compare(a->ordinary, b->ordinary);
    if (!order) order = u64_app_modules_live_data_capability_map_compare(a->live, b->live);
    return order;
}
struct app_modules_nested_drawing_capability_list app_modules_nested_drawing_capability_list_clone(struct app_modules_nested_drawing_capability_list x) {
    struct app_modules_nested_drawing_capability_list copy = COPY(x);
    EACH (item, copy) *item = app_modules_nested_drawing_capability_clone(item);
    return copy;
}
bool app_modules_nested_drawing_capability_list_equal(struct app_modules_nested_drawing_capability_list a, struct app_modules_nested_drawing_capability_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(app_modules_nested_drawing_capability_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int app_modules_nested_drawing_capability_list_compare(struct app_modules_nested_drawing_capability_list a, struct app_modules_nested_drawing_capability_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = app_modules_nested_drawing_capability_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_app_modules_live_drawing_capability_map u64_app_modules_live_drawing_capability_map_clone(struct u64_app_modules_live_drawing_capability_map x) {
    struct u64_app_modules_live_drawing_capability_map copy = COPY(x);
    EACH (item, copy) {
        item->value = app_modules_live_drawing_capability_clone(&item->value);
    }
    return copy;
}
bool u64_app_modules_live_drawing_capability_map_equal(struct u64_app_modules_live_drawing_capability_map a, struct u64_app_modules_live_drawing_capability_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && app_modules_live_drawing_capability_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_app_modules_live_drawing_capability_map_compare(struct u64_app_modules_live_drawing_capability_map a, struct u64_app_modules_live_drawing_capability_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = app_modules_live_drawing_capability_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct app_modules_pending_drawing_capability app_modules_pending_drawing_capability_clone(const struct app_modules_pending_drawing_capability *x) {
    struct app_modules_pending_drawing_capability copy = *x;
#if APPLE_SESSION_IBEX_CARRIER
    copy.inbox = app_modules_nested_drawing_capability_list_clone(copy.inbox);
#endif
    copy.ordinary = api_call_drawing_capability_list_clone(copy.ordinary);
    copy.live = u64_app_modules_live_drawing_capability_map_clone(copy.live);
    return copy;
}
bool app_modules_pending_drawing_capability_equal(const struct app_modules_pending_drawing_capability *a, const struct app_modules_pending_drawing_capability *b) {
    return a->next == b->next
#if APPLE_SESSION_IBEX_CARRIER
        && app_modules_nested_drawing_capability_list_equal(a->inbox, b->inbox)
#endif
        && api_call_drawing_capability_list_equal(a->ordinary, b->ordinary)
        && u64_app_modules_live_drawing_capability_map_equal(a->live, b->live);
}
int app_modules_pending_drawing_capability_compare(const struct app_modules_pending_drawing_capability *a, const struct app_modules_pending_drawing_capability *b) {
    int order = 0;
    if (!order) order = (a->next > b->next) - (a->next < b->next);
#if APPLE_SESSION_IBEX_CARRIER
    if (!order) order = app_modules_nested_drawing_capability_list_compare(a->inbox, b->inbox);
#endif
    if (!order) order = api_call_drawing_capability_list_compare(a->ordinary, b->ordinary);
    if (!order) order = u64_app_modules_live_drawing_capability_map_compare(a->live, b->live);
    return order;
}
struct notice notice_clone(const struct notice *x) {
    struct notice copy = *x;
    switch (copy.kind) {
    case NOTICE_START:
        copy.start.args = u8_list_clone(copy.start.args);
        break;
    default:
        break;
    }
    return copy;
}
bool notice_equal(const struct notice *a, const struct notice *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case NOTICE_CANCEL:
        return a->cancel == b->cancel;
    case NOTICE_START:
        return a->start.id == b->start.id && capability_info_equal(&a->start.stamp, &b->start.stamp) && a->start.stream == b->start.stream && a->start.gesture == b->start.gesture && content_owner_id_option_equal(a->start.origin, b->start.origin) && slice_equal(a->start.target, b->start.target) && u8_list_equal(a->start.args, b->start.args);
    default:
        return true;
    }
}
int notice_compare(const struct notice *a, const struct notice *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case NOTICE_CANCEL: {
        return (a->cancel > b->cancel) - (a->cancel < b->cancel);
    }
    case NOTICE_START: {
        int order = (a->start.id > b->start.id) - (a->start.id < b->start.id);
        if (!order) order = capability_info_compare(&a->start.stamp, &b->start.stamp);
        if (!order) order = (a->start.stream > b->start.stream) - (a->start.stream < b->start.stream);
        if (!order) order = (a->start.gesture > b->start.gesture) - (a->start.gesture < b->start.gesture);
        if (!order) order = content_owner_id_option_compare(a->start.origin, b->start.origin);
        if (!order) order = slice_compare(a->start.target, b->start.target);
        return order ? order : u8_list_compare(a->start.args, b->start.args);
    }
    default:
        return 0;
    }
}
struct boot_bytes_storage boot_bytes_storage_clone(const struct boot_bytes_storage *x) {
    struct boot_bytes_storage copy = *x;
    switch (copy.kind) {
    case BOOT_BYTES_STORAGE_BUNDLED:
        copy.bundled = u8_list_clone(copy.bundled);
        break;
    case BOOT_BYTES_STORAGE_HEAP:
        copy.heap = u8_list_clone(copy.heap);
        break;
    default:
        break;
    }
    return copy;
}
bool boot_bytes_storage_equal(const struct boot_bytes_storage *a, const struct boot_bytes_storage *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BOOT_BYTES_STORAGE_BUNDLED:
        return u8_list_equal(a->bundled, b->bundled);
    case BOOT_BYTES_STORAGE_HEAP:
        return u8_list_equal(a->heap, b->heap);
#if EXACT_MACOS
    case BOOT_BYTES_STORAGE_MAPPED:
        return (a->mapped.first == b->mapped.first || (a->mapped.first && b->mapped.first && (*a->mapped.first) == (*b->mapped.first))) && a->mapped.second == b->mapped.second;
#endif
    default:
        return true;
    }
}
int boot_bytes_storage_compare(const struct boot_bytes_storage *a, const struct boot_bytes_storage *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BOOT_BYTES_STORAGE_BUNDLED: {
        return u8_list_compare(a->bundled, b->bundled);
    }
    case BOOT_BYTES_STORAGE_HEAP: {
        return u8_list_compare(a->heap, b->heap);
    }
#if EXACT_MACOS
    case BOOT_BYTES_STORAGE_MAPPED: {
        int order = (!a->mapped.first || !b->mapped.first ? !!a->mapped.first - !!b->mapped.first : ((*a->mapped.first) > (*b->mapped.first)) - ((*a->mapped.first) < (*b->mapped.first)));
        return order ? order : (a->mapped.second > b->mapped.second) - (a->mapped.second < b->mapped.second);
    }
#endif
    default:
        return 0;
    }
}
struct boot_bytes boot_bytes_clone(const struct boot_bytes *x) {
    struct boot_bytes copy = *x;
    copy.value = boot_bytes_storage_clone(&copy.value);
    return copy;
}
bool boot_bytes_equal(const struct boot_bytes *a, const struct boot_bytes *b) {
    return boot_bytes_storage_equal(&a->value, &b->value);
}
int boot_bytes_compare(const struct boot_bytes *a, const struct boot_bytes *b) {
    return boot_bytes_storage_compare(&a->value, &b->value);
}
struct button_metrics_snapshot button_metrics_snapshot_clone(const struct button_metrics_snapshot *x) {
    return *x;
}
bool button_metrics_snapshot_equal(const struct button_metrics_snapshot *a, const struct button_metrics_snapshot *b) {
    return a->symbol == b->symbol && a->generation == b->generation && a->context == b->context && a->measure == b->measure && a->release == b->release;
}
int button_metrics_snapshot_compare(const struct button_metrics_snapshot *a, const struct button_metrics_snapshot *b) {
    int order = 0;
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->context > b->context) - (a->context < b->context);
    if (!order) order = 0;
    return order ? order : 0;
}
struct hours_owned hours_owned_clone(const struct hours_owned *x) {
    return *x;
}
bool hours_owned_equal(const struct hours_owned *a, const struct hours_owned *b) {
    return a->value == b->value;
}
int hours_owned_compare(const struct hours_owned *a, const struct hours_owned *b) {
    return (a->value > b->value) - (a->value < b->value);
}
struct window_product window_product_clone(const struct window_product *x) {
    struct window_product copy = *x;
    copy.app = SHARE(copy.app);
    copy.admission = i32_option_boot_admitted_slice_result_pair_option_clone(copy.admission);
    return copy;
}
bool window_product_equal(const struct window_product *a, const struct window_product *b) {
    return (a->app == b->app || (a->app && b->app && exact_app_equal(a->app, b->app))) && i32_option_boot_admitted_slice_result_pair_option_equal(a->admission, b->admission);
}
int window_product_compare(const struct window_product *a, const struct window_product *b) {
    int order = (!a->app || !b->app ? !!a->app - !!b->app : exact_app_compare(a->app, b->app));
    return order ? order : i32_option_boot_admitted_slice_result_pair_option_compare(a->admission, b->admission);
}
struct plain plain_clone(const struct plain *x) {
    return *x;
}
bool plain_equal(const struct plain *a, const struct plain *b) {
    return a->value == b->value;
}
int plain_compare(const struct plain *a, const struct plain *b) {
    return 0;
}
struct apple_gesture_session apple_gesture_session_clone(const struct apple_gesture_session *x) {
    struct apple_gesture_session copy = *x;
    copy.engine = engine_clone(&copy.engine);
    copy.runtime = gesture_runtime_clone(&copy.runtime);
    copy.height_nodes = u64_list_clone(copy.height_nodes);
    copy.last_events = gesture_program_event_list_clone(copy.last_events);
    copy.press = press_claim_clone(&copy.press);
    copy.pending_haptics = haptic_cue_list_clone(copy.pending_haptics);
    copy.pending_commits = gesture_commit_list_clone(copy.pending_commits);
    return copy;
}
bool apple_gesture_session_equal(const struct apple_gesture_session *a, const struct apple_gesture_session *b) {
    return engine_equal(&a->engine, &b->engine) && gesture_runtime_equal(&a->runtime, &b->runtime) && u64_list_equal(a->height_nodes, b->height_nodes) && gesture_program_event_list_equal(a->last_events, b->last_events) && press_claim_equal(&a->press, &b->press) && haptic_cue_list_equal(a->pending_haptics, b->pending_haptics) && gesture_commit_list_equal(a->pending_commits, b->pending_commits);
}
int apple_gesture_session_compare(const struct apple_gesture_session *a, const struct apple_gesture_session *b) {
    int order = engine_compare(&a->engine, &b->engine);
    if (!order) order = gesture_runtime_compare(&a->runtime, &b->runtime);
    if (!order) order = u64_list_compare(a->height_nodes, b->height_nodes);
    if (!order) order = gesture_program_event_list_compare(a->last_events, b->last_events);
    if (!order) order = press_claim_compare(&a->press, &b->press);
    if (!order) order = haptic_cue_list_compare(a->pending_haptics, b->pending_haptics);
    return order ? order : gesture_commit_list_compare(a->pending_commits, b->pending_commits);
}
struct gesture_registration gesture_registration_clone(const struct gesture_registration *x) {
    return *x;
}
bool gesture_registration_equal(const struct gesture_registration *a, const struct gesture_registration *b) {
    return a->primary == b->primary && a->photo == b->photo && a->press_only == b->press_only && a->handoff == b->handoff && a->minimum == b->minimum;
}
int gesture_registration_compare(const struct gesture_registration *a, const struct gesture_registration *b) {
    int order = (a->primary > b->primary) - (a->primary < b->primary);
    if (!order) order = (a->photo > b->photo) - (a->photo < b->photo);
    if (!order) order = (a->press_only > b->press_only) - (a->press_only < b->press_only);
    if (!order) order = (a->handoff > b->handoff) - (a->handoff < b->handoff);
    return order ? order : (a->minimum > b->minimum) - (a->minimum < b->minimum);
}
struct apple_ibex_carrier apple_ibex_carrier_clone(const struct apple_ibex_carrier *x) {
    struct apple_ibex_carrier copy = *x;
    copy.reply = u8_list_clone(copy.reply);
    return copy;
}
bool apple_ibex_carrier_equal(const struct apple_ibex_carrier *a, const struct apple_ibex_carrier *b) {
    return a->carrier == b->carrier && u8_list_equal(a->reply, b->reply) && slice_equal(a->error, b->error);
}
int apple_ibex_carrier_compare(const struct apple_ibex_carrier *a, const struct apple_ibex_carrier *b) {
    int order = 0;
    if (!order) order = u8_list_compare(a->reply, b->reply);
    return order ? order : slice_compare(a->error, b->error);
}
struct local_event local_event_clone(const struct local_event *x) {
    struct local_event copy = *x;
    switch (copy.kind) {
    case LOCAL_EVENT_DONE:
        copy.done.body = u8_list_clone(copy.done.body);
        break;
    default:
        break;
    }
    return copy;
}
bool local_event_equal(const struct local_event *a, const struct local_event *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LOCAL_EVENT_DONE:
        return a->done.id == b->done.id && a->done.ok == b->done.ok && u8_list_equal(a->done.body, b->done.body);
    default:
        return true;
    }
}
int local_event_compare(const struct local_event *a, const struct local_event *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LOCAL_EVENT_DONE: {
        int order = (a->done.id > b->done.id) - (a->done.id < b->done.id);
        if (!order) order = (a->done.ok > b->done.ok) - (a->done.ok < b->done.ok);
        return order ? order : u8_list_compare(a->done.body, b->done.body);
    }
    default:
        return 0;
    }
}
struct local_event_list local_event_list_clone(struct local_event_list x) {
    struct local_event_list copy = COPY(x);
    EACH (item, copy) *item = local_event_clone(item);
    return copy;
}
bool local_event_list_equal(struct local_event_list a, struct local_event_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(local_event_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int local_event_list_compare(struct local_event_list a, struct local_event_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = local_event_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bridge_state bridge_state_clone(const struct bridge_state *x) {
    struct bridge_state copy = *x;
    copy.events = local_event_list_clone(copy.events);
    return copy;
}
bool bridge_state_equal(const struct bridge_state *a, const struct bridge_state *b) {
    return a->cancelled == b->cancelled && local_event_list_equal(a->events, b->events);
}
int bridge_state_compare(const struct bridge_state *a, const struct bridge_state *b) {
    int order = (a->cancelled > b->cancelled) - (a->cancelled < b->cancelled);
    return order ? order : local_event_list_compare(a->events, b->events);
}
struct local_bridge local_bridge_clone(const struct local_bridge *x) {
    struct local_bridge copy = *x;
    copy.state = bridge_state_clone(&copy.state);
    return copy;
}
bool local_bridge_equal(const struct local_bridge *a, const struct local_bridge *b) {
    return bridge_state_equal(&a->state, &b->state) && a->wake == b->wake;
}
int local_bridge_compare(const struct local_bridge *a, const struct local_bridge *b) {
    int order = bridge_state_compare(&a->state, &b->state);
    return order ? order : 0;
}
struct identifiers_cursor identifiers_cursor_clone(const struct identifiers_cursor *x) {
    struct identifiers_cursor copy = *x;
    copy.names = u32_u32_slice_bool_triple_map_clone(copy.names);
    return copy;
}
bool identifiers_cursor_equal(const struct identifiers_cursor *a, const struct identifiers_cursor *b) {
    return u64_u64_pair_option_equal(a->since, b->since) && u32_u32_slice_bool_triple_map_equal(a->names, b->names);
}
int identifiers_cursor_compare(const struct identifiers_cursor *a, const struct identifiers_cursor *b) {
    int order = u64_u64_pair_option_compare(a->since, b->since);
    return order ? order : u32_u32_slice_bool_triple_map_compare(a->names, b->names);
}
struct kept_secrets kept_secrets_clone(const struct kept_secrets *x) {
    return *x;
}
bool kept_secrets_equal(const struct kept_secrets *a, const struct kept_secrets *b) {
    return a->value == b->value;
}
int kept_secrets_compare(const struct kept_secrets *a, const struct kept_secrets *b) {
    return 0;
}
struct platform_measure platform_measure_clone(const struct platform_measure *x) {
    return *x;
}
bool platform_measure_equal(const struct platform_measure *a, const struct platform_measure *b) {
    return a->value == b->value;
}
int platform_measure_compare(const struct platform_measure *a, const struct platform_measure *b) {
    return 0;
}
struct app_modules_pending_data_capability_option app_modules_pending_data_capability_option_clone(struct app_modules_pending_data_capability_option x) {
    struct app_modules_pending_data_capability_option copy = x;
    if (copy.some) copy.value = app_modules_pending_data_capability_clone(&copy.value);
    return copy;
}
bool app_modules_pending_data_capability_option_equal(struct app_modules_pending_data_capability_option a, struct app_modules_pending_data_capability_option b) {
    return a.some == b.some && (!a.some || app_modules_pending_data_capability_equal(&a.value, &b.value));
}
int app_modules_pending_data_capability_option_compare(struct app_modules_pending_data_capability_option a, struct app_modules_pending_data_capability_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return app_modules_pending_data_capability_compare(&a.value, &b.value);
}
struct wake_box wake_box_clone(const struct wake_box *x) {
    return *x;
}
bool wake_box_equal(const struct wake_box *a, const struct wake_box *b) {
    return a->ctx == b->ctx && a->wake == b->wake && a->drop_fn == b->drop_fn;
}
int wake_box_compare(const struct wake_box *a, const struct wake_box *b) {
    int order = (a->ctx > b->ctx) - (a->ctx < b->ctx);
    if (!order) order = 0;
    return order ? order : 0;
}
struct wake_box_option wake_box_option_clone(struct wake_box_option x) {
    return x;
}
bool wake_box_option_equal(struct wake_box_option a, struct wake_box_option b) {
    return a.some == b.some && (!a.some || wake_box_equal(&a.value, &b.value));
}
int wake_box_option_compare(struct wake_box_option a, struct wake_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return wake_box_compare(&a.value, &b.value);
}
struct window_io window_io_clone(const struct window_io *x) {
    struct window_io copy = *x;
    copy.nav_bytes = u8_list_clone(copy.nav_bytes);
#if EXACT_APPLE_WORLD
    copy.surface_args = u8_list_clone(copy.surface_args);
#endif
    return copy;
}
bool window_io_equal(const struct window_io *a, const struct window_io *b) {
    return slice_equal(a->intent_url, b->intent_url)
        && slice_equal(a->intent_target, b->intent_target)
        && u8_list_equal(a->nav_bytes, b->nav_bytes)
#if EXACT_APPLE_WORLD
        && u8_list_equal(a->surface_args, b->surface_args)
#endif
#if !EXACT_CORE_PRODUCT
        && wake_box_option_equal(a->wake_guard, b->wake_guard)
#endif
        ;
}
int window_io_compare(const struct window_io *a, const struct window_io *b) {
    int order = 0;
    if (!order) order = slice_compare(a->intent_url, b->intent_url);
    if (!order) order = slice_compare(a->intent_target, b->intent_target);
    if (!order) order = u8_list_compare(a->nav_bytes, b->nav_bytes);
#if EXACT_APPLE_WORLD
    if (!order) order = u8_list_compare(a->surface_args, b->surface_args);
#endif
#if !EXACT_CORE_PRODUCT
    if (!order) order = wake_box_option_compare(a->wake_guard, b->wake_guard);
#endif
    return order;
}
struct session_drawing_option session_drawing_option_clone(struct session_drawing_option x) {
    struct session_drawing_option copy = x;
    if (copy.some) copy.value = session_drawing_clone(&copy.value);
    return copy;
}
bool session_drawing_option_equal(struct session_drawing_option a, struct session_drawing_option b) {
    return a.some == b.some && (!a.some || session_drawing_equal(&a.value, &b.value));
}
int session_drawing_option_compare(struct session_drawing_option a, struct session_drawing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return session_drawing_compare(&a.value, &b.value);
}
struct session_state_core_engine_core_engine session_state_core_engine_core_engine_clone(const struct session_state_core_engine_core_engine *x) {
    struct session_state_core_engine_core_engine copy = *x;
#if APPLE_SESSION_APP_MODULES
    copy.modules = app_modules_pending_data_capability_option_clone(copy.modules);
#endif
    copy.engine = loaded_loaded_core_engine_core_engine_callback_option_clone(copy.engine);
    copy.carried = slice_exchange_map_clone(copy.carried);
    copy.window_io = window_io_clone(&copy.window_io);
#if EXACT_SOUNDS || !EXACT_CORE_PRODUCT
    copy.sounds = voices_clone(&copy.sounds);
#endif
#if EXACT_APPLE_CANVAS
    copy.canvas = session_drawing_option_clone(copy.canvas);
#endif
    return copy;
}
bool session_state_core_engine_core_engine_equal(const struct session_state_core_engine_core_engine *a, const struct session_state_core_engine_core_engine *b) {
    return true
#if APPLE_SESSION_APP_MODULES
        && app_modules_pending_data_capability_option_equal(a->modules, b->modules)
#endif
        && loaded_loaded_core_engine_core_engine_callback_option_equal(a->engine, b->engine)
        && slice_equal(a->error, b->error)
        && slice_exchange_map_equal(a->carried, b->carried)
        && window_io_equal(&a->window_io, &b->window_io)
        && i64_option_equal(a->clock_origin, b->clock_origin)
        && f64_option_equal(a->uptime_at_zero, b->uptime_at_zero)
#if EXACT_SOUNDS || !EXACT_CORE_PRODUCT
        && voices_equal(&a->sounds, &b->sounds)
#endif
        && slice_equal(a->output, b->output)
        && a->settle == b->settle
        && a->turns == b->turns
#if EXACT_APPLE_CANVAS
        && session_drawing_option_equal(a->canvas, b->canvas)
#endif
        ;
}
int session_state_core_engine_core_engine_compare(const struct session_state_core_engine_core_engine *a, const struct session_state_core_engine_core_engine *b) {
    int order = 0;
#if APPLE_SESSION_APP_MODULES
    if (!order) order = app_modules_pending_data_capability_option_compare(a->modules, b->modules);
#endif
    if (!order) order = loaded_loaded_core_engine_core_engine_callback_option_compare(a->engine, b->engine);
    if (!order) order = slice_compare(a->error, b->error);
    if (!order) order = slice_exchange_map_compare(a->carried, b->carried);
    if (!order) order = window_io_compare(&a->window_io, &b->window_io);
    if (!order) order = i64_option_compare(a->clock_origin, b->clock_origin);
    if (!order) order = f64_option_compare(a->uptime_at_zero, b->uptime_at_zero);
#if EXACT_SOUNDS || !EXACT_CORE_PRODUCT
    if (!order) order = voices_compare(&a->sounds, &b->sounds);
#endif
    if (!order) order = slice_compare(a->output, b->output);
    if (!order) order = 0;
    if (!order) order = (a->turns > b->turns) - (a->turns < b->turns);
#if EXACT_APPLE_CANVAS
    if (!order) order = session_drawing_option_compare(a->canvas, b->canvas);
#endif
    return order;
}
struct app_modules_pending_drawing_capability_option app_modules_pending_drawing_capability_option_clone(struct app_modules_pending_drawing_capability_option x) {
    struct app_modules_pending_drawing_capability_option copy = x;
    if (copy.some) copy.value = app_modules_pending_drawing_capability_clone(&copy.value);
    return copy;
}
bool app_modules_pending_drawing_capability_option_equal(struct app_modules_pending_drawing_capability_option a, struct app_modules_pending_drawing_capability_option b) {
    return a.some == b.some && (!a.some || app_modules_pending_drawing_capability_equal(&a.value, &b.value));
}
int app_modules_pending_drawing_capability_option_compare(struct app_modules_pending_drawing_capability_option a, struct app_modules_pending_drawing_capability_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return app_modules_pending_drawing_capability_compare(&a.value, &b.value);
}
struct session_state_core_drawing session_state_core_drawing_clone(const struct session_state_core_drawing *x) {
    struct session_state_core_drawing copy = *x;
#if APPLE_SESSION_APP_MODULES
    copy.modules = app_modules_pending_drawing_capability_option_clone(copy.modules);
#endif
    copy.engine = loaded_loaded_core_drawing_callback_option_clone(copy.engine);
    copy.carried = slice_exchange_map_clone(copy.carried);
    copy.window_io = window_io_clone(&copy.window_io);
#if EXACT_SOUNDS || !EXACT_CORE_PRODUCT
    copy.sounds = voices_clone(&copy.sounds);
#endif
#if EXACT_APPLE_CANVAS
    copy.canvas = session_drawing_option_clone(copy.canvas);
#endif
    return copy;
}
bool session_state_core_drawing_equal(const struct session_state_core_drawing *a, const struct session_state_core_drawing *b) {
    return true
#if APPLE_SESSION_APP_MODULES
        && app_modules_pending_drawing_capability_option_equal(a->modules, b->modules)
#endif
        && loaded_loaded_core_drawing_callback_option_equal(a->engine, b->engine)
        && slice_equal(a->error, b->error)
        && slice_exchange_map_equal(a->carried, b->carried)
        && window_io_equal(&a->window_io, &b->window_io)
        && i64_option_equal(a->clock_origin, b->clock_origin)
        && f64_option_equal(a->uptime_at_zero, b->uptime_at_zero)
#if EXACT_SOUNDS || !EXACT_CORE_PRODUCT
        && voices_equal(&a->sounds, &b->sounds)
#endif
        && slice_equal(a->output, b->output)
        && a->settle == b->settle
        && a->turns == b->turns
#if EXACT_APPLE_CANVAS
        && session_drawing_option_equal(a->canvas, b->canvas)
#endif
        ;
}
int session_state_core_drawing_compare(const struct session_state_core_drawing *a, const struct session_state_core_drawing *b) {
    int order = 0;
#if APPLE_SESSION_APP_MODULES
    if (!order) order = app_modules_pending_drawing_capability_option_compare(a->modules, b->modules);
#endif
    if (!order) order = loaded_loaded_core_drawing_callback_option_compare(a->engine, b->engine);
    if (!order) order = slice_compare(a->error, b->error);
    if (!order) order = slice_exchange_map_compare(a->carried, b->carried);
    if (!order) order = window_io_compare(&a->window_io, &b->window_io);
    if (!order) order = i64_option_compare(a->clock_origin, b->clock_origin);
    if (!order) order = f64_option_compare(a->uptime_at_zero, b->uptime_at_zero);
#if EXACT_SOUNDS || !EXACT_CORE_PRODUCT
    if (!order) order = voices_compare(&a->sounds, &b->sounds);
#endif
    if (!order) order = slice_compare(a->output, b->output);
    if (!order) order = 0;
    if (!order) order = (a->turns > b->turns) - (a->turns < b->turns);
#if EXACT_APPLE_CANVAS
    if (!order) order = session_drawing_option_compare(a->canvas, b->canvas);
#endif
    return order;
}
struct wake_record wake_record_clone(struct wake_record x) {
    return x;
}
bool wake_record_equal(struct wake_record a, struct wake_record b) {
    return a.incarnation == b.incarnation && a.revision == b.revision && a.held == b.held;
}
int wake_record_compare(struct wake_record a, struct wake_record b) {
    int order = (a.incarnation > b.incarnation) - (a.incarnation < b.incarnation);
    if (!order) order = (a.revision > b.revision) - (a.revision < b.revision);
    return order ? order : (a.held > b.held) - (a.held < b.held);
}
struct orientation_sample orientation_sample_clone(const struct orientation_sample *x) {
    return *x;
}
bool orientation_sample_equal(const struct orientation_sample *a, const struct orientation_sample *b) {
    return a->manifest == b->manifest && a->platform == b->platform && a->natural == b->natural && a->observed == b->observed;
}
int orientation_sample_compare(const struct orientation_sample *a, const struct orientation_sample *b) {
    int order = (a->manifest > b->manifest) - (a->manifest < b->manifest);
    if (!order) order = (a->platform > b->platform) - (a->platform < b->platform);
    if (!order) order = (a->natural > b->natural) - (a->natural < b->natural);
    return order ? order : (a->observed > b->observed) - (a->observed < b->observed);
}
struct exact_reorder_row exact_reorder_row_clone(const struct exact_reorder_row *x) {
    return *x;
}
bool exact_reorder_row_equal(const struct exact_reorder_row *a, const struct exact_reorder_row *b) {
    return a->node == b->node && a->role == b->role && a->parent_list == b->parent_list && a->row_node == b->row_node && a->flags == b->flags && a->index == b->index && a->id_len == b->id_len && a->row_y == b->row_y && a->row_height == b->row_height;
}
int exact_reorder_row_compare(const struct exact_reorder_row *a, const struct exact_reorder_row *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->role > b->role) - (a->role < b->role);
    if (!order) order = (a->parent_list > b->parent_list) - (a->parent_list < b->parent_list);
    if (!order) order = (a->row_node > b->row_node) - (a->row_node < b->row_node);
    if (!order) order = (a->flags > b->flags) - (a->flags < b->flags);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = (a->id_len > b->id_len) - (a->id_len < b->id_len);
    if (!order) order = (a->row_y > b->row_y) - (a->row_y < b->row_y);
    return order ? order : (a->row_height > b->row_height) - (a->row_height < b->row_height);
}
struct links_registry links_registry_clone(const struct links_registry *x) {
    return *x;
}
bool links_registry_equal(const struct links_registry *a, const struct links_registry *b) {
    return a->open_at_creation == b->open_at_creation
        && a->accessible == b->accessible
        && a->requests == b->requests
        && a->account_requests == b->account_requests
        && a->lists == b->lists
        && a->list_seek == b->list_seek
        && a->router == b->router
        && a->transport == b->transport
#if !EXACT_ANDROID
        && border_grid_option_equal(a->border_grid, b->border_grid)
#endif
#if EXACT_APPLE
        && a->settings == b->settings
#endif
#if !EXACT_ANDROID
        && row_pair_config_option_equal(a->row_pairs, b->row_pairs)
#endif
        ;
}
int links_registry_compare(const struct links_registry *a, const struct links_registry *b) {
    int order = 0;
    if (!order) order = (a->open_at_creation > b->open_at_creation) - (a->open_at_creation < b->open_at_creation);
    if (!order) order = (a->accessible > b->accessible) - (a->accessible < b->accessible);
    if (!order) order = (a->requests > b->requests) - (a->requests < b->requests);
    if (!order) order = (a->account_requests > b->account_requests) - (a->account_requests < b->account_requests);
    if (!order) order = (a->lists > b->lists) - (a->lists < b->lists);
    if (!order) order = (a->list_seek > b->list_seek) - (a->list_seek < b->list_seek);
    if (!order) order = (a->router > b->router) - (a->router < b->router);
    if (!order) order = (a->transport > b->transport) - (a->transport < b->transport);
#if !EXACT_ANDROID
    if (!order) order = border_grid_option_compare(a->border_grid, b->border_grid);
#endif
#if EXACT_APPLE
    if (!order) order = 0;
#endif
#if !EXACT_ANDROID
    if (!order) order = row_pair_config_option_compare(a->row_pairs, b->row_pairs);
#endif
    return order;
}
struct mac_calls_wake mac_calls_wake_clone(const struct mac_calls_wake *x) {
    return *x;
}
bool mac_calls_wake_equal(const struct mac_calls_wake *a, const struct mac_calls_wake *b) {
    return a->context == b->context && a->notify == b->notify && a->release == b->release;
}
int mac_calls_wake_compare(const struct mac_calls_wake *a, const struct mac_calls_wake *b) {
    int order = (a->context > b->context) - (a->context < b->context);
    if (!order) order = 0;
    return order ? order : 0;
}
struct runtime runtime_clone(const struct runtime *x) {
    return *x;
}
bool runtime_equal(const struct runtime *a, const struct runtime *b) {
    (void)a;
    (void)b;
    return true
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
        && a->http == b->http
#endif
#if APPLE_SESSION_IBEX_CARRIER
        && a->ibex == b->ibex
#endif
        ;
}
int runtime_compare(const struct runtime *a, const struct runtime *b) {
    (void)a;
    (void)b;
    int order = 0;
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
    if (!order) order = 0;
#endif
#if APPLE_SESSION_IBEX_CARRIER
    if (!order) order = 0;
#endif
    return order;
}
struct upload upload_clone(struct upload x) {
    return x;
}
bool upload_equal(struct upload a, struct upload b) {
    return a.open == b.open && a.start == b.start;
}
int upload_compare(struct upload a, struct upload b) {
    int order = 0;
    return order ? order : 0;
}
struct upload_option upload_option_clone(struct upload_option x) {
    return x;
}
bool upload_option_equal(struct upload_option a, struct upload_option b) {
    return a.some == b.some && (!a.some || upload_equal(a.value, b.value));
}
int upload_option_compare(struct upload_option a, struct upload_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return upload_compare(a.value, b.value);
}
struct download download_clone(const struct download *x) {
    return *x;
}
bool download_equal(const struct download *a, const struct download *b) {
    return slice_equal(a->folder, b->folder) && a->start == b->start;
}
int download_compare(const struct download *a, const struct download *b) {
    int order = slice_compare(a->folder, b->folder);
    return order ? order : 0;
}
struct download_option download_option_clone(struct download_option x) {
    return x;
}
bool download_option_equal(struct download_option a, struct download_option b) {
    return a.some == b.some && (!a.some || download_equal(&a.value, &b.value));
}
int download_option_compare(struct download_option a, struct download_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return download_compare(&a.value, &b.value);
}
struct sender_data_capability sender_data_capability_clone(const struct sender_data_capability *x) {
    return *x;
}
bool sender_data_capability_equal(const struct sender_data_capability *a, const struct sender_data_capability *b) {
    return a->owner == b->owner
        && a->start == b->start
        && a->control == b->control
#if EXACT_APP_UPLOAD
        && upload_option_equal(a->upload, b->upload)
#endif
#if EXACT_APP_DOWNLOAD
        && download_option_equal(a->download, b->download)
#endif
        ;
}
int sender_data_capability_compare(const struct sender_data_capability *a, const struct sender_data_capability *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
#if EXACT_APP_UPLOAD
    if (!order) order = upload_option_compare(a->upload, b->upload);
#endif
#if EXACT_APP_DOWNLOAD
    if (!order) order = download_option_compare(a->download, b->download);
#endif
    return order;
}
struct completion completion_clone(const struct completion *x) {
    struct completion copy = *x;
    copy.result = u8_list_api_call_failure_result_option_clone(copy.result);
    return copy;
}
bool completion_equal(const struct completion *a, const struct completion *b) {
    return true
#if APPLE_SESSION_DATA_ACTOR
        && a->actor == b->actor
#endif
        && a->ticket == b->ticket
        && a->id == b->id
        && u8_list_api_call_failure_result_option_equal(a->result, b->result);
}
int completion_compare(const struct completion *a, const struct completion *b) {
    int order = 0;
#if APPLE_SESSION_DATA_ACTOR
    if (!order) order = 0;
#endif
    if (!order) order = (a->ticket > b->ticket) - (a->ticket < b->ticket);
    if (!order) order = (a->id > b->id) - (a->id < b->id);
    if (!order) order = u8_list_api_call_failure_result_option_compare(a->result, b->result);
    return order;
}
struct mac_calls_request mac_calls_request_clone(const struct mac_calls_request *x) {
    struct mac_calls_request copy = *x;
    switch (copy.kind) {
#if APPLE_SESSION_DATA_ACTOR && EXACT_APP_HTTP
    case MAC_CALLS_REQUEST_FETCHED:
        copy.fetched.second = lease_clone(&copy.fetched.second);
        break;
#endif
#if APPLE_SESSION_DATA_ACTOR
    case MAC_CALLS_REQUEST_RESET:
        copy.reset = scope_clone(&copy.reset);
        break;
#endif
#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
    case MAC_CALLS_REQUEST_COMPLETE:
        copy.complete = completion_clone(&copy.complete);
        break;
#endif
    case MAC_CALLS_REQUEST_CALLS:
#if EXACT_SOUNDS
        copy.calls.first = api_call_data_capability_list_clone(copy.calls.first);
#else
        copy.calls.first = api_call_drawing_capability_list_clone(copy.calls.first);
#endif
#if APPLE_SESSION_DATA_ACTOR
        copy.calls.second = lease_clone(&copy.calls.second);
#endif
        break;
    default:
        break;
    }
    return copy;
}
bool mac_calls_request_equal(const struct mac_calls_request *a, const struct mac_calls_request *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
    case MAC_CALLS_REQUEST_CONFIGURE:
        return sender_data_capability_equal(&a->configure, &b->configure);
#endif
#if APPLE_SESSION_DATA_ACTOR && EXACT_APP_HTTP
    case MAC_CALLS_REQUEST_FETCHED:
        return a->fetched.first == b->fetched.first && lease_equal(&a->fetched.second, &b->fetched.second) && data_capability_equal(&a->fetched.third, &b->fetched.third);
#endif
#if APPLE_SESSION_DATA_ACTOR
    case MAC_CALLS_REQUEST_RESET:
        return scope_equal(&a->reset, &b->reset);
#endif
#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
    case MAC_CALLS_REQUEST_COMPLETE:
        return completion_equal(&a->complete, &b->complete);
#endif
    case MAC_CALLS_REQUEST_CALLS:
        return true
#if EXACT_SOUNDS
            && api_call_data_capability_list_equal(a->calls.first, b->calls.first)
#else
            && api_call_drawing_capability_list_equal(a->calls.first, b->calls.first)
#endif
#if APPLE_SESSION_DATA_ACTOR
            && lease_equal(&a->calls.second, &b->calls.second)
#endif
            ;
    default:
        return true;
    }
}
int mac_calls_request_compare(const struct mac_calls_request *a, const struct mac_calls_request *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
    case MAC_CALLS_REQUEST_CONFIGURE: {
        return sender_data_capability_compare(&a->configure, &b->configure);
    }
#endif
#if APPLE_SESSION_DATA_ACTOR && EXACT_APP_HTTP
    case MAC_CALLS_REQUEST_FETCHED: {
        int order = 0;
        if (!order) order = lease_compare(&a->fetched.second, &b->fetched.second);
        return order ? order : data_capability_compare(&a->fetched.third, &b->fetched.third);
    }
#endif
#if APPLE_SESSION_DATA_ACTOR
    case MAC_CALLS_REQUEST_RESET: {
        return scope_compare(&a->reset, &b->reset);
    }
#endif
#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
    case MAC_CALLS_REQUEST_COMPLETE: {
        return completion_compare(&a->complete, &b->complete);
    }
#endif
    case MAC_CALLS_REQUEST_CALLS: {
        int order = 0;
#if EXACT_SOUNDS
        if (!order) order = api_call_data_capability_list_compare(a->calls.first, b->calls.first);
#else
        if (!order) order = api_call_drawing_capability_list_compare(a->calls.first, b->calls.first);
#endif
#if APPLE_SESSION_DATA_ACTOR
        if (!order) order = lease_compare(&a->calls.second, &b->calls.second);
#endif
        return order;
    }
    default:
        return 0;
    }
}
struct actor_sources actor_sources_clone(struct actor_sources x) {
    return x;
}
bool actor_sources_equal(struct actor_sources a, struct actor_sources b) {
    return slice_equal(a.value, b.value);
}
int actor_sources_compare(struct actor_sources a, struct actor_sources b) {
    return slice_compare(a.value, b.value);
}
struct actor_issued actor_issued_clone(const struct actor_issued *x) {
    struct actor_issued copy = *x;
    copy.epochs = u64_u64_slice_pair_map_clone(copy.epochs);
    return copy;
}
bool actor_issued_equal(const struct actor_issued *a, const struct actor_issued *b) {
    return actor_sources_equal(a->sources, b->sources) && u64_u64_slice_pair_map_equal(a->epochs, b->epochs);
}
int actor_issued_compare(const struct actor_issued *a, const struct actor_issued *b) {
    int order = actor_sources_compare(a->sources, b->sources);
    return order ? order : u64_u64_slice_pair_map_compare(a->epochs, b->epochs);
}
struct worker worker_clone(const struct worker *x) {
    struct worker copy = *x;
#if APPLE_SESSION_DATA_ACTOR
    copy.issued = actor_issued_clone(&copy.issued);
    copy.scope = scope_clone(&copy.scope);
#endif
    return copy;
}
bool worker_equal(const struct worker *a, const struct worker *b) {
    return true
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
        && a->http == b->http
#endif
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_UPLOAD
        && upload_option_equal(a->upload, b->upload)
#endif
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_DOWNLOAD
        && download_option_equal(a->download, b->download)
#endif
        && a->requests == b->requests
        && a->replies == b->replies
#if APPLE_SESSION_DATA_ACTOR
        && actor_issued_equal(&a->issued, &b->issued)
        && scope_equal(&a->scope, &b->scope)
#endif
        && a->waiting == b->waiting
#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
        && a->nested == b->nested
#endif
        ;
}
int worker_compare(const struct worker *a, const struct worker *b) {
    int order = 0;
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
    if (!order) order = 0;
#endif
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_UPLOAD
    if (!order) order = upload_option_compare(a->upload, b->upload);
#endif
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_DOWNLOAD
    if (!order) order = download_option_compare(a->download, b->download);
#endif
    if (!order) order = 0;
    if (!order) order = 0;
#if APPLE_SESSION_DATA_ACTOR
    if (!order) order = actor_issued_compare(&a->issued, &b->issued);
    if (!order) order = scope_compare(&a->scope, &b->scope);
#endif
    if (!order) order = (a->waiting > b->waiting) - (a->waiting < b->waiting);
#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
    if (!order) order = 0;
#endif
    return order;
}
struct actor actor_clone(const struct actor *x) {
    struct actor copy = *x;
    copy.scope = scope_clone(&copy.scope);
    return copy;
}
bool actor_equal(const struct actor *a, const struct actor *b) {
    return actor_sources_equal(a->sources, b->sources)
        && scope_equal(&a->scope, &b->scope)
        && a->vm == b->vm
        && u8_x32_equal(&a->digest, &b->digest)
#if EXACT_APP_HTTP
        && a->http == b->http
#endif
        && a->calls == b->calls;
}
int actor_compare(const struct actor *a, const struct actor *b) {
    int order = 0;
    if (!order) order = actor_sources_compare(a->sources, b->sources);
    if (!order) order = scope_compare(&a->scope, &b->scope);
    if (!order) order = 0;
    if (!order) order = u8_x32_compare(&a->digest, &b->digest);
#if EXACT_APP_HTTP
    if (!order) order = 0;
#endif
    if (!order) order = 0;
    return order;
}
struct jobs jobs_clone(const struct jobs *x) {
    struct jobs copy = *x;
#if APPLE_SESSION_DATA_ACTOR
    copy.actor = actor_clone(&copy.actor);
#endif
    return copy;
}
bool jobs_equal(const struct jobs *a, const struct jobs *b) {
    return true
#if APPLE_SESSION_DATA_ACTOR
        && actor_equal(&a->actor, &b->actor)
#endif
        && a->live == b->live
        && a->dispatch == b->dispatch;
}
int jobs_compare(const struct jobs *a, const struct jobs *b) {
    int order = 0;
#if APPLE_SESSION_DATA_ACTOR
    if (!order) order = actor_compare(&a->actor, &b->actor);
#endif
    if (!order) order = 0;
    if (!order) order = 0;
    return order;
}
struct label_text label_text_clone(const struct label_text *x) {
    return *x;
}
bool label_text_equal(const struct label_text *a, const struct label_text *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LABEL_TEXT_INLINE:
        return a->inline_.len == b->inline_.len && u8_x22_equal(&a->inline_.bytes, &b->inline_.bytes);
    case LABEL_TEXT_HEAP:
        return slice_equal(a->heap, b->heap);
    default:
        return true;
    }
}
int label_text_compare(const struct label_text *a, const struct label_text *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LABEL_TEXT_INLINE: {
        int order = (a->inline_.len > b->inline_.len) - (a->inline_.len < b->inline_.len);
        return order ? order : u8_x22_compare(&a->inline_.bytes, &b->inline_.bytes);
    }
    case LABEL_TEXT_HEAP: {
        return slice_compare(a->heap, b->heap);
    }
    default:
        return 0;
    }
}
struct entry entry_clone(const struct entry *x) {
    return *x;
}
bool entry_equal(const struct entry *a, const struct entry *b) {
    return label_text_equal(&a->text, &b->text) && axis_offer_equal(a->width, b->width) && scene_metrics_equal(a->answer, b->answer) && a->paragraph == b->paragraph;
}
int entry_compare(const struct entry *a, const struct entry *b) {
    int order = label_text_compare(&a->text, &b->text);
    if (!order) order = axis_offer_compare(a->width, b->width);
    if (!order) order = scene_metrics_compare(a->answer, b->answer);
    return order ? order : (a->paragraph > b->paragraph) - (a->paragraph < b->paragraph);
}
struct paragraph_slot paragraph_slot_clone(const struct paragraph_slot *x) {
    return *x;
}
bool paragraph_slot_equal(const struct paragraph_slot *a, const struct paragraph_slot *b) {
    return paragraph_equal(&a->value, &b->value) && a->refs == b->refs;
}
int paragraph_slot_compare(const struct paragraph_slot *a, const struct paragraph_slot *b) {
    int order = paragraph_compare(&a->value, &b->value);
    return order ? order : (a->refs > b->refs) - (a->refs < b->refs);
}
struct way way_clone(struct way x) {
    return x;
}
bool way_equal(struct way a, struct way b) {
    return a.tag == b.tag && a.slot == b.slot;
}
int way_compare(struct way a, struct way b) {
    int order = (a.tag > b.tag) - (a.tag < b.tag);
    return order ? order : (a.slot > b.slot) - (a.slot < b.slot);
}
struct way_x8 way_x8_clone(const struct way_x8 *x) {
    return *x;
}
bool way_x8_equal(const struct way_x8 *a, const struct way_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(way_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int way_x8_compare(const struct way_x8 *a, const struct way_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = way_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct way_x8_x128 way_x8_x128_clone(const struct way_x8_x128 *x) {
    return *x;
}
bool way_x8_x128_equal(const struct way_x8_x128 *a, const struct way_x8_x128 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(way_x8_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int way_x8_x128_compare(const struct way_x8_x128 *a, const struct way_x8_x128 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = way_x8_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct entry_list entry_list_clone(struct entry_list x) {
    struct entry_list copy = COPY(x);
    return copy;
}
bool entry_list_equal(struct entry_list a, struct entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int entry_list_compare(struct entry_list a, struct entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct paragraph_slot_list paragraph_slot_list_clone(struct paragraph_slot_list x) {
    struct paragraph_slot_list copy = COPY(x);
    return copy;
}
bool paragraph_slot_list_equal(struct paragraph_slot_list a, struct paragraph_slot_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(paragraph_slot_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int paragraph_slot_list_compare(struct paragraph_slot_list a, struct paragraph_slot_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = paragraph_slot_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cache cache_clone(const struct cache *x) {
    struct cache copy = *x;
    copy.slots = entry_list_clone(copy.slots);
    copy.paragraphs = paragraph_slot_list_clone(copy.paragraphs);
    return copy;
}
bool cache_equal(const struct cache *a, const struct cache *b) {
    return way_x8_x128_equal(&a->buckets, &b->buckets) && u8_x128_equal(&a->lens, &b->lens) && entry_list_equal(a->slots, b->slots) && paragraph_slot_list_equal(a->paragraphs, b->paragraphs);
}
int cache_compare(const struct cache *a, const struct cache *b) {
    int order = way_x8_x128_compare(&a->buckets, &b->buckets);
    if (!order) order = u8_x128_compare(&a->lens, &b->lens);
    if (!order) order = entry_list_compare(a->slots, b->slots);
    return order ? order : paragraph_slot_list_compare(a->paragraphs, b->paragraphs);
}
struct mac_text_labels mac_text_labels_clone(const struct mac_text_labels *x) {
    struct mac_text_labels copy = *x;
    copy.cache = copy.cache ? BOX(cache_clone(copy.cache)) : nullptr;
    return copy;
}
bool mac_text_labels_equal(const struct mac_text_labels *a, const struct mac_text_labels *b) {
    return a->platform == b->platform && (a->cache == b->cache || (a->cache && b->cache && cache_equal(a->cache, b->cache)));
}
int mac_text_labels_compare(const struct mac_text_labels *a, const struct mac_text_labels *b) {
    int order = 0;
    return order ? order : (!a->cache || !b->cache ? !!a->cache - !!b->cache : cache_compare(a->cache, b->cache));
}
struct range_host range_host_clone(const struct range_host *x) {
    return *x;
}
bool range_host_equal(const struct range_host *a, const struct range_host *b) {
    return a->host == b->host && a->read == b->read && a->release == b->release;
}
int range_host_compare(const struct range_host *a, const struct range_host *b) {
    int order = (a->host > b->host) - (a->host < b->host);
    if (!order) order = 0;
    return order ? order : 0;
}
struct settings_preferences settings_preferences_clone(const struct settings_preferences *x) {
    return *x;
}
bool settings_preferences_equal(const struct settings_preferences *a, const struct settings_preferences *b) {
    return slice_equal(a->bundle, b->bundle);
}
int settings_preferences_compare(const struct settings_preferences *a, const struct settings_preferences *b) {
    return slice_compare(a->bundle, b->bundle);
}
struct probe probe_clone(const struct probe *x) {
    return *x;
}
bool probe_equal(const struct probe *a, const struct probe *b) {
    return settings_preferences_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int probe_compare(const struct probe *a, const struct probe *b) {
    int order = settings_preferences_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct snapshot_held snapshot_held_clone(const struct snapshot_held *x) {
    struct snapshot_held copy = *x;
    copy.scene = snapshot_snapshot_clone(&copy.scene);
    copy.grid = pixel_grid_clone(&copy.grid);
    copy.stack = u32_list_clone(copy.stack);
    copy.order = u32_list_clone(copy.order);
    copy.all = u32_list_clone(copy.all);
    copy.modal_nodes = u32_set_clone(copy.modal_nodes);
    copy.entries = scene_entry_list_clone(copy.entries);
    return copy;
}
bool snapshot_held_equal(const struct snapshot_held *a, const struct snapshot_held *b) {
    return snapshot_snapshot_equal(&a->scene, &b->scene) && pixel_grid_equal(&a->grid, &b->grid) && u32_list_equal(a->stack, b->stack) && u32_list_equal(a->order, b->order) && a->order_ready == b->order_ready && u32_list_equal(a->all, b->all) && a->all_ready == b->all_ready && u32_set_equal(a->modal_nodes, b->modal_nodes) && scene_entry_list_equal(a->entries, b->entries) && slice_equal(a->name, b->name) && slice_equal(a->error, b->error);
}
int snapshot_held_compare(const struct snapshot_held *a, const struct snapshot_held *b) {
    int order = snapshot_snapshot_compare(&a->scene, &b->scene);
    if (!order) order = pixel_grid_compare(&a->grid, &b->grid);
    if (!order) order = u32_list_compare(a->stack, b->stack);
    if (!order) order = u32_list_compare(a->order, b->order);
    if (!order) order = (a->order_ready > b->order_ready) - (a->order_ready < b->order_ready);
    if (!order) order = u32_list_compare(a->all, b->all);
    if (!order) order = (a->all_ready > b->all_ready) - (a->all_ready < b->all_ready);
    if (!order) order = u32_set_compare(a->modal_nodes, b->modal_nodes);
    if (!order) order = scene_entry_list_compare(a->entries, b->entries);
    if (!order) order = slice_compare(a->name, b->name);
    return order ? order : slice_compare(a->error, b->error);
}
struct exact_pixel_rect exact_pixel_rect_clone(const struct exact_pixel_rect *x) {
    return *x;
}
bool exact_pixel_rect_equal(const struct exact_pixel_rect *a, const struct exact_pixel_rect *b) {
    return a->x == b->x && a->y == b->y && a->width == b->width && a->height == b->height;
}
int exact_pixel_rect_compare(const struct exact_pixel_rect *a, const struct exact_pixel_rect *b) {
    int order = (a->x > b->x) - (a->x < b->x);
    if (!order) order = (a->y > b->y) - (a->y < b->y);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    return order ? order : (a->height > b->height) - (a->height < b->height);
}
struct sound_record sound_record_clone(const struct sound_record *x) {
    return *x;
}
bool sound_record_equal(const struct sound_record *a, const struct sound_record *b) {
    return a->id == b->id && a->at == b->at && a->gain == b->gain && a->rate == b->rate && a->pan == b->pan && a->ramp == b->ramp && (a->text == b->text || (a->text && b->text && (*a->text) == (*b->text))) && a->text_len == b->text_len && a->kind == b->kind;
}
int sound_record_compare(const struct sound_record *a, const struct sound_record *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    if (!order) order = (a->at > b->at) - (a->at < b->at);
    if (!order) order = (a->gain > b->gain) - (a->gain < b->gain);
    if (!order) order = (a->rate > b->rate) - (a->rate < b->rate);
    if (!order) order = (a->pan > b->pan) - (a->pan < b->pan);
    if (!order) order = (a->ramp > b->ramp) - (a->ramp < b->ramp);
    if (!order) order = (!a->text || !b->text ? !!a->text - !!b->text : ((*a->text) > (*b->text)) - ((*a->text) < (*b->text)));
    if (!order) order = (a->text_len > b->text_len) - (a->text_len < b->text_len);
    return order ? order : (a->kind > b->kind) - (a->kind < b->kind);
}
struct platform_styled_measure platform_styled_measure_clone(const struct platform_styled_measure *x) {
    return *x;
}
bool platform_styled_measure_equal(const struct platform_styled_measure *a, const struct platform_styled_measure *b) {
    return a->value == b->value;
}
int platform_styled_measure_compare(const struct platform_styled_measure *a, const struct platform_styled_measure *b) {
    return 0;
}
struct tier2_host_state tier2_host_state_clone(const struct tier2_host_state *x) {
    return *x;
}
bool tier2_host_state_equal(const struct tier2_host_state *a, const struct tier2_host_state *b) {
    return a->shaper == b->shaper && a->env_revision == b->env_revision;
}
int tier2_host_state_compare(const struct tier2_host_state *a, const struct tier2_host_state *b) {
    int order = 0;
    return order ? order : (a->env_revision > b->env_revision) - (a->env_revision < b->env_revision);
}
struct url_session_task url_session_task_clone(const struct url_session_task *x) {
    return *x;
}
bool url_session_task_equal(const struct url_session_task *a, const struct url_session_task *b) {
    return a->first == b->first && a->second == b->second;
}
int url_session_task_compare(const struct url_session_task *a, const struct url_session_task *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : 0;
}
struct hop hop_clone(const struct hop *x) {
    return *x;
}
bool hop_equal(const struct hop *a, const struct hop *b) {
    return a->out == b->out && a->progress == b->progress;
}
int hop_compare(const struct hop *a, const struct hop *b) {
    int order = (a->out > b->out) - (a->out < b->out);
    return order ? order : 0;
}
struct column_rect_c column_rect_c_clone(struct column_rect_c x) {
    return x;
}
bool column_rect_c_equal(struct column_rect_c a, struct column_rect_c b) {
    return a.column == b.column && a.x_px == b.x_px && a.width_px == b.width_px && a.visible == b.visible;
}
int column_rect_c_compare(struct column_rect_c a, struct column_rect_c b) {
    int order = (a.column > b.column) - (a.column < b.column);
    if (!order) order = (a.x_px > b.x_px) - (a.x_px < b.x_px);
    if (!order) order = (a.width_px > b.width_px) - (a.width_px < b.width_px);
    return order ? order : (a.visible > b.visible) - (a.visible < b.visible);
}
struct reserved_regions reserved_regions_clone(const struct reserved_regions *x) {
    return *x;
}
bool reserved_regions_equal(const struct reserved_regions *a, const struct reserved_regions *b) {
    return (a->rows == b->rows || (a->rows && b->rows && reserved_region_equal(a->rows, b->rows))) && a->count == b->count;
}
int reserved_regions_compare(const struct reserved_regions *a, const struct reserved_regions *b) {
    int order = (!a->rows || !b->rows ? !!a->rows - !!b->rows : reserved_region_compare(a->rows, b->rows));
    return order ? order : (a->count > b->count) - (a->count < b->count);
}
struct app_handle app_handle_clone(const struct app_handle *x) {
    struct app_handle copy = *x;
    copy.plan_bytes = u8_list_clone(copy.plan_bytes);
    return copy;
}
bool app_handle_equal(const struct app_handle *a, const struct app_handle *b) {
    return u8_list_equal(a->plan_bytes, b->plan_bytes);
}
int app_handle_compare(const struct app_handle *a, const struct app_handle *b) {
    return u8_list_compare(a->plan_bytes, b->plan_bytes);
}
struct launch_app_handle launch_app_handle_clone(const struct launch_app_handle *x) {
    struct launch_app_handle copy = *x;
    copy.product = SHARE(copy.product);
    return copy;
}
bool launch_app_handle_equal(const struct launch_app_handle *a, const struct launch_app_handle *b) {
    return (a->product == b->product || (a->product && b->product && window_product_equal(a->product, b->product)))
#if EXACT_HOST_APPKIT
        && slice_option_equal(a->window_name, b->window_name)
#endif
        ;
}
int launch_app_handle_compare(const struct launch_app_handle *a, const struct launch_app_handle *b) {
    int order = 0;
    if (!order) order = (!a->product || !b->product ? !!a->product - !!b->product : window_product_compare(a->product, b->product));
#if EXACT_HOST_APPKIT
    if (!order) order = slice_option_compare(a->window_name, b->window_name);
#endif
    return order;
}
struct exact_window_candidate exact_window_candidate_clone(const struct exact_window_candidate *x) {
    return *x;
}
bool exact_window_candidate_equal(const struct exact_window_candidate *a, const struct exact_window_candidate *b) {
    return a->id == b->id && (a->opening == b->opening || (a->opening && b->opening && (*a->opening) == (*b->opening)));
}
int exact_window_candidate_compare(const struct exact_window_candidate *a, const struct exact_window_candidate *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    return order ? order : (!a->opening || !b->opening ? !!a->opening - !!b->opening : ((*a->opening) > (*b->opening)) - ((*a->opening) < (*b->opening)));
}
struct settings_preferences_option settings_preferences_option_clone(struct settings_preferences_option x) {
    return x;
}
bool settings_preferences_option_equal(struct settings_preferences_option a, struct settings_preferences_option b) {
    return a.some == b.some && (!a.some || settings_preferences_equal(&a.value, &b.value));
}
int settings_preferences_option_compare(struct settings_preferences_option a, struct settings_preferences_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return settings_preferences_compare(&a.value, &b.value);
}
struct launch_app_handle_option launch_app_handle_option_clone(struct launch_app_handle_option x) {
    struct launch_app_handle_option copy = x;
    if (copy.some) copy.value = launch_app_handle_clone(&copy.value);
    return copy;
}
bool launch_app_handle_option_equal(struct launch_app_handle_option a, struct launch_app_handle_option b) {
    return a.some == b.some && (!a.some || launch_app_handle_equal(&a.value, &b.value));
}
int launch_app_handle_option_compare(struct launch_app_handle_option a, struct launch_app_handle_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return launch_app_handle_compare(&a.value, &b.value);
}
struct notice_list notice_list_clone(struct notice_list x) {
    struct notice_list copy = COPY(x);
    EACH (item, copy) *item = notice_clone(item);
    return copy;
}
bool notice_list_equal(struct notice_list a, struct notice_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(notice_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int notice_list_compare(struct notice_list a, struct notice_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = notice_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
#if EXACT_APPLE && EXACT_HOST_APPKIT && EXACT_ROOT_SETTINGS
static struct plan_value_option probe_as_root_settings__load(void *self, const struct plan *plan, uint32_t id);
static void probe_as_root_settings__save(void *self, const struct plan *plan, uint32_t id, const struct plan_value *value);

static struct plan_value_option probe_as_root_settings__load(void *self, const struct plan *plan, uint32_t id) {
    return probe_load(self, plan, id);
}

static void probe_as_root_settings__save(void *self, const struct plan *plan, uint32_t id, const struct plan_value *value) {
    probe_save(self, plan, id, value);
}

struct root_settings probe_as_root_settings(const struct probe *self) {
    return (struct root_settings){
        .self = (void *)self,
        .load = probe_as_root_settings__load,
        .save = probe_as_root_settings__save,
    };
}

#endif

#if EXACT_APPLE && (!EXACT_CORE_PRODUCT || EXACT_ROOT_SETTINGS || EXACT_CORE_DYNAMIC)
static struct plan_value_option settings_preferences_as_root_settings__load(void *self, const struct plan *plan, uint32_t id);
static void settings_preferences_as_root_settings__save(void *self, const struct plan *plan, uint32_t id, const struct plan_value *value);

static struct plan_value_option settings_preferences_as_root_settings__load(void *self, const struct plan *plan, uint32_t id) {
    return settings_preferences_load(self, plan, id);
}

static void settings_preferences_as_root_settings__save(void *self, const struct plan *plan, uint32_t id, const struct plan_value *value) {
    settings_preferences_save(self, plan, id, value);
}

struct root_settings settings_preferences_as_root_settings(const struct settings_preferences *self) {
    return (struct root_settings){
        .self = (void *)self,
        .load = settings_preferences_as_root_settings__load,
        .save = settings_preferences_as_root_settings__save,
    };
}

#endif

static struct scene_metrics platform_measure_as_api_platform__measure(void *self, struct slice text, float size, float width);

static struct scene_metrics platform_measure_as_api_platform__measure(void *self, struct slice text, float size, float width) {
    return platform_measure_measure(self, text, size, width);
}

struct api_platform platform_measure_as_api_platform(const struct platform_measure *self) {
    return (struct api_platform){
        .self = (void *)self,
        .measure = platform_measure_as_api_platform__measure,
    };
}

#if EXACT_HOST_APPKIT
static struct scene_metrics mac_text_labels_as_styled_platform__measure(void *self, const struct text_measure_request *request);
static struct scene_metrics mac_text_labels_as_styled_platform__measure_single_line_field(void *self, const struct text_measure_request *request);
static struct scene_metrics mac_text_labels_as_styled_platform__measure_field(void *self, const struct text_measure_request *request);
static struct scene_metrics mac_text_labels_as_styled_platform__measure_bare_field(void *self, const struct text_measure_request *request);

static struct scene_metrics mac_text_labels_as_styled_platform__measure(void *self, const struct text_measure_request *request) {
    return mac_text_labels_measure(self, request);
}

static struct scene_metrics mac_text_labels_as_styled_platform__measure_single_line_field(void *self, const struct text_measure_request *request) {
    return mac_text_labels_measure_single_line_field(self, request);
}

static struct scene_metrics mac_text_labels_as_styled_platform__measure_field(void *self, const struct text_measure_request *request) {
    return mac_text_labels_measure_field(self, request);
}

static struct scene_metrics mac_text_labels_as_styled_platform__measure_bare_field(void *self, const struct text_measure_request *request) {
    return mac_text_labels_measure_bare_field(self, request);
}

struct styled_platform mac_text_labels_as_styled_platform(const struct mac_text_labels *self) {
    return (struct styled_platform){
        .self = (void *)self,
        .measure = mac_text_labels_as_styled_platform__measure,
        .measure_single_line_field = mac_text_labels_as_styled_platform__measure_single_line_field,
        .measure_field = mac_text_labels_as_styled_platform__measure_field,
        .measure_bare_field = mac_text_labels_as_styled_platform__measure_bare_field,
    };
}

#endif

static struct scene_metrics plain_as_styled_platform__measure(void *self, const struct text_measure_request *request);
static struct scene_metrics plain_as_styled_platform__measure_single_line_field(void *self, const struct text_measure_request *request);
static struct scene_metrics plain_as_styled_platform__measure_field(void *self, const struct text_measure_request *request);
static struct scene_metrics plain_as_styled_platform__measure_bare_field(void *self, const struct text_measure_request *request);

static struct scene_metrics plain_as_styled_platform__measure(void *self, const struct text_measure_request *request) {
    return plain_measure(self, request);
}

static struct scene_metrics plain_as_styled_platform__measure_single_line_field(void *self, const struct text_measure_request *request) {
    return plain_as_styled_platform__measure_field(self, request);
}

static struct scene_metrics plain_as_styled_platform__measure_field(void *self, const struct text_measure_request *request) {
    return plain_as_styled_platform__measure(self, request);
}

static struct scene_metrics plain_as_styled_platform__measure_bare_field(void *self, const struct text_measure_request *request) {
    return plain_as_styled_platform__measure_field(self, request);
}

struct styled_platform plain_as_styled_platform(const struct plain *self) {
    return (struct styled_platform){
        .self = (void *)self,
        .measure = plain_as_styled_platform__measure,
        .measure_single_line_field = plain_as_styled_platform__measure_single_line_field,
        .measure_field = plain_as_styled_platform__measure_field,
        .measure_bare_field = plain_as_styled_platform__measure_bare_field,
    };
}

static struct scene_metrics platform_styled_measure_as_styled_platform__measure(void *self, const struct text_measure_request *request);
static struct scene_metrics platform_styled_measure_as_styled_platform__measure_single_line_field(void *self, const struct text_measure_request *request);
static struct scene_metrics platform_styled_measure_as_styled_platform__measure_field(void *self, const struct text_measure_request *request);
static struct scene_metrics platform_styled_measure_as_styled_platform__measure_bare_field(void *self, const struct text_measure_request *request);

static struct scene_metrics platform_styled_measure_as_styled_platform__measure(void *self, const struct text_measure_request *request) {
    return platform_styled_measure_measure(self, request);
}

static struct scene_metrics platform_styled_measure_as_styled_platform__measure_single_line_field(void *self, const struct text_measure_request *request) {
    return platform_styled_measure_measure_single_line_field(self, request);
}

static struct scene_metrics platform_styled_measure_as_styled_platform__measure_field(void *self, const struct text_measure_request *request) {
    return platform_styled_measure_measure_field(self, request);
}

static struct scene_metrics platform_styled_measure_as_styled_platform__measure_bare_field(void *self, const struct text_measure_request *request) {
    return platform_styled_measure_measure_bare_field(self, request);
}

struct styled_platform platform_styled_measure_as_styled_platform(const struct platform_styled_measure *self) {
    return (struct styled_platform){
        .self = (void *)self,
        .measure = platform_styled_measure_as_styled_platform__measure,
        .measure_single_line_field = platform_styled_measure_as_styled_platform__measure_single_line_field,
        .measure_field = platform_styled_measure_as_styled_platform__measure_field,
        .measure_bare_field = platform_styled_measure_as_styled_platform__measure_bare_field,
    };
}
