// Copies, equality and order of the types of model.h.
#include "model.h"

struct protocol_kind protocol_kind_clone(struct protocol_kind x) {
    return x;
}
bool protocol_kind_equal(struct protocol_kind a, struct protocol_kind b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PROTOCOL_KIND_DURABLE:
        return a.durable == b.durable;
    default:
        return true;
    }
}
int protocol_kind_compare(struct protocol_kind a, struct protocol_kind b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PROTOCOL_KIND_DURABLE: {
        return (a.durable > b.durable) - (a.durable < b.durable);
    }
    default:
        return 0;
    }
}
struct capability_info capability_info_clone(const struct capability_info *x) {
    return *x;
}
bool capability_info_equal(const struct capability_info *a, const struct capability_info *b) {
    return a->ticket == b->ticket && a->session == b->session && a->generation == b->generation && a->owner == b->owner && protocol_kind_equal(a->kind, b->kind);
}
int capability_info_compare(const struct capability_info *a, const struct capability_info *b) {
    int order = (a->ticket > b->ticket) - (a->ticket < b->ticket);
    if (!order) order = (a->session > b->session) - (a->session < b->session);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->owner > b->owner) - (a->owner < b->owner);
    return order ? order : protocol_kind_compare(a->kind, b->kind);
}
struct protocol_source protocol_source_clone(struct protocol_source x) {
    return x;
}
bool protocol_source_equal(struct protocol_source a, struct protocol_source b) {
    return a.file == b.file && a.start == b.start && a.end == b.end;
}
int protocol_source_compare(struct protocol_source a, struct protocol_source b) {
    int order = (a.file > b.file) - (a.file < b.file);
    if (!order) order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.end > b.end) - (a.end < b.end);
}
struct verdict_list verdict_list_clone(struct verdict_list x) {
    struct verdict_list copy = COPY(x);
    return copy;
}
bool verdict_list_equal(struct verdict_list a, struct verdict_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int verdict_list_compare(struct verdict_list a, struct verdict_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fixture_x10 fixture_x10_clone(const struct fixture_x10 *x) {
    return *x;
}
bool fixture_x10_equal(const struct fixture_x10 *a, const struct fixture_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int fixture_x10_compare(const struct fixture_x10 *a, const struct fixture_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct sync_call_list sync_call_list_clone(struct sync_call_list x) {
    struct sync_call_list copy = COPY(x);
    return copy;
}
bool sync_call_list_equal(struct sync_call_list a, struct sync_call_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int sync_call_list_compare(struct sync_call_list a, struct sync_call_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_verdict_pair u64_verdict_pair_clone(struct u64_verdict_pair x) {
    return x;
}
bool u64_verdict_pair_equal(struct u64_verdict_pair a, struct u64_verdict_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u64_verdict_pair_compare(struct u64_verdict_pair a, struct u64_verdict_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u64_verdict_pair_option u64_verdict_pair_option_clone(struct u64_verdict_pair_option x) {
    return x;
}
bool u64_verdict_pair_option_equal(struct u64_verdict_pair_option a, struct u64_verdict_pair_option b) {
    return a.some == b.some && (!a.some || u64_verdict_pair_equal(a.value, b.value));
}
int u64_verdict_pair_option_compare(struct u64_verdict_pair_option a, struct u64_verdict_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_verdict_pair_compare(a.value, b.value);
}
struct protocol_source_option protocol_source_option_clone(struct protocol_source_option x) {
    return x;
}
bool protocol_source_option_equal(struct protocol_source_option a, struct protocol_source_option b) {
    return a.some == b.some && (!a.some || protocol_source_equal(a.value, b.value));
}
int protocol_source_option_compare(struct protocol_source_option a, struct protocol_source_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return protocol_source_compare(a.value, b.value);
}
struct verdict_option verdict_option_clone(struct verdict_option x) {
    return x;
}
bool verdict_option_equal(struct verdict_option a, struct verdict_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int verdict_option_compare(struct verdict_option a, struct verdict_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct verdict_bool_pair verdict_bool_pair_clone(struct verdict_bool_pair x) {
    return x;
}
bool verdict_bool_pair_equal(struct verdict_bool_pair a, struct verdict_bool_pair b) {
    return a.first == b.first && a.second == b.second;
}
int verdict_bool_pair_compare(struct verdict_bool_pair a, struct verdict_bool_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_protocol_kind_pair slice_protocol_kind_pair_clone(struct slice_protocol_kind_pair x) {
    return x;
}
bool slice_protocol_kind_pair_equal(struct slice_protocol_kind_pair a, struct slice_protocol_kind_pair b) {
    return slice_equal(a.first, b.first) && protocol_kind_equal(a.second, b.second);
}
int slice_protocol_kind_pair_compare(struct slice_protocol_kind_pair a, struct slice_protocol_kind_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : protocol_kind_compare(a.second, b.second);
}
struct slice_protocol_kind_pair_option slice_protocol_kind_pair_option_clone(struct slice_protocol_kind_pair_option x) {
    return x;
}
bool slice_protocol_kind_pair_option_equal(struct slice_protocol_kind_pair_option a, struct slice_protocol_kind_pair_option b) {
    return a.some == b.some && (!a.some || slice_protocol_kind_pair_equal(a.value, b.value));
}
int slice_protocol_kind_pair_option_compare(struct slice_protocol_kind_pair_option a, struct slice_protocol_kind_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_protocol_kind_pair_compare(a.value, b.value);
}
struct fixture_list fixture_list_clone(struct fixture_list x) {
    struct fixture_list copy = COPY(x);
    return copy;
}
bool fixture_list_equal(struct fixture_list a, struct fixture_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int fixture_list_compare(struct fixture_list a, struct fixture_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
