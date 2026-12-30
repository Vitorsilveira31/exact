// Copies, equality and order of the types of scroll-placement.h.
#include "scroll-placement.h"

struct policy policy_clone(struct policy x) {
    return x;
}
bool policy_equal(struct policy a, struct policy b) {
    return a.start == b.start && a.follow_end == b.follow_end;
}
int policy_compare(struct policy a, struct policy b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.follow_end > b.follow_end) - (a.follow_end < b.follow_end);
}
struct scroll_placement_payload scroll_placement_payload_clone(struct scroll_placement_payload x) {
    return x;
}
bool scroll_placement_payload_equal(struct scroll_placement_payload a, struct scroll_placement_payload b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SCROLL_PLACEMENT_PAYLOAD_FOLLOW:
        return a.follow.run == b.follow.run && a.follow.total == b.follow.total;
    case SCROLL_PLACEMENT_PAYLOAD_DELTA:
        return a.delta.run == b.delta.run && a.delta.total == b.delta.total;
    default:
        return true;
    }
}
int scroll_placement_payload_compare(struct scroll_placement_payload a, struct scroll_placement_payload b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SCROLL_PLACEMENT_PAYLOAD_FOLLOW: {
        int order = (a.follow.run > b.follow.run) - (a.follow.run < b.follow.run);
        return order ? order : (a.follow.total > b.follow.total) - (a.follow.total < b.follow.total);
    }
    case SCROLL_PLACEMENT_PAYLOAD_DELTA: {
        int order = (a.delta.run > b.delta.run) - (a.delta.run < b.delta.run);
        return order ? order : (a.delta.total > b.delta.total) - (a.delta.total < b.delta.total);
    }
    default:
        return 0;
    }
}
struct scroll_placement_request scroll_placement_request_clone(struct scroll_placement_request x) {
    return x;
}
bool scroll_placement_request_equal(struct scroll_placement_request a, struct scroll_placement_request b) {
    return a.sequence == b.sequence && a.input_epoch == b.input_epoch && scroll_placement_payload_equal(a.payload, b.payload);
}
int scroll_placement_request_compare(struct scroll_placement_request a, struct scroll_placement_request b) {
    int order = (a.sequence > b.sequence) - (a.sequence < b.sequence);
    if (!order) order = (a.input_epoch > b.input_epoch) - (a.input_epoch < b.input_epoch);
    return order ? order : scroll_placement_payload_compare(a.payload, b.payload);
}
struct scroll_placement_geometry scroll_placement_geometry_clone(const struct scroll_placement_geometry *x) {
    return *x;
}
bool scroll_placement_geometry_equal(const struct scroll_placement_geometry *a, const struct scroll_placement_geometry *b) {
    return a->count == b->count && a->extent == b->extent && a->viewport == b->viewport && f64_x2_equal(&a->insets, &b->insets) && a->end_measured == b->end_measured;
}
int scroll_placement_geometry_compare(const struct scroll_placement_geometry *a, const struct scroll_placement_geometry *b) {
    int order = (a->count > b->count) - (a->count < b->count);
    if (!order) order = (a->extent > b->extent) - (a->extent < b->extent);
    if (!order) order = (a->viewport > b->viewport) - (a->viewport < b->viewport);
    if (!order) order = f64_x2_compare(&a->insets, &b->insets);
    return order ? order : (a->end_measured > b->end_measured) - (a->end_measured < b->end_measured);
}
struct scroll_placement_turn scroll_placement_turn_clone(const struct scroll_placement_turn *x) {
    return *x;
}
bool scroll_placement_turn_equal(const struct scroll_placement_turn *a, const struct scroll_placement_turn *b) {
    return scroll_placement_geometry_equal(&a->geometry, &b->geometry) && a->displacement == b->displacement && a->reveal == b->reveal;
}
int scroll_placement_turn_compare(const struct scroll_placement_turn *a, const struct scroll_placement_turn *b) {
    int order = scroll_placement_geometry_compare(&a->geometry, &b->geometry);
    if (!order) order = (a->displacement > b->displacement) - (a->displacement < b->displacement);
    return order ? order : (a->reveal > b->reveal) - (a->reveal < b->reveal);
}
struct report report_clone(struct report x) {
    return x;
}
bool report_equal(struct report a, struct report b) {
    return a.epoch == b.epoch && a.offset == b.offset && a.maximum == b.maximum && a.live == b.live && a.origin == b.origin;
}
int report_compare(struct report a, struct report b) {
    int order = (a.epoch > b.epoch) - (a.epoch < b.epoch);
    if (!order) order = (a.offset > b.offset) - (a.offset < b.offset);
    if (!order) order = (a.maximum > b.maximum) - (a.maximum < b.maximum);
    if (!order) order = (a.live > b.live) - (a.live < b.live);
    return order ? order : (a.origin > b.origin) - (a.origin < b.origin);
}
struct ack ack_clone(struct ack x) {
    return x;
}
bool ack_equal(struct ack a, struct ack b) {
    return a.sequence == b.sequence && a.epoch == b.epoch && a.run == b.run && a.applied == b.applied && a.offset == b.offset && a.cancelled == b.cancelled;
}
int ack_compare(struct ack a, struct ack b) {
    int order = (a.sequence > b.sequence) - (a.sequence < b.sequence);
    if (!order) order = (a.epoch > b.epoch) - (a.epoch < b.epoch);
    if (!order) order = (a.run > b.run) - (a.run < b.run);
    if (!order) order = (a.applied > b.applied) - (a.applied < b.applied);
    if (!order) order = (a.offset > b.offset) - (a.offset < b.offset);
    return order ? order : (a.cancelled > b.cancelled) - (a.cancelled < b.cancelled);
}
struct planner planner_clone(const struct planner *x) {
    return *x;
}
bool planner_equal(const struct planner *a, const struct planner *b) {
    return a->pixel == b->pixel && a->geom_count == b->geom_count && f64_x4_equal(&a->geom, &b->geom) && f64_x2_equal(&a->pos, &b->pos) && f64_x2_equal(&a->run, &b->run) && u32_u32_u32_triple_equal(a->seq, b->seq) && u32_u32_pair_equal(a->epochs, b->epochs) && a->flags == b->flags && policy_equal(a->policy, b->policy);
}
int planner_compare(const struct planner *a, const struct planner *b) {
    int order = (a->pixel > b->pixel) - (a->pixel < b->pixel);
    if (!order) order = (a->geom_count > b->geom_count) - (a->geom_count < b->geom_count);
    if (!order) order = f64_x4_compare(&a->geom, &b->geom);
    if (!order) order = f64_x2_compare(&a->pos, &b->pos);
    if (!order) order = f64_x2_compare(&a->run, &b->run);
    if (!order) order = u32_u32_u32_triple_compare(a->seq, b->seq);
    if (!order) order = u32_u32_pair_compare(a->epochs, b->epochs);
    if (!order) order = (a->flags > b->flags) - (a->flags < b->flags);
    return order ? order : policy_compare(a->policy, b->policy);
}
struct scroll_placement_request_option scroll_placement_request_option_clone(struct scroll_placement_request_option x) {
    return x;
}
bool scroll_placement_request_option_equal(struct scroll_placement_request_option a, struct scroll_placement_request_option b) {
    return a.some == b.some && (!a.some || scroll_placement_request_equal(a.value, b.value));
}
int scroll_placement_request_option_compare(struct scroll_placement_request_option a, struct scroll_placement_request_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scroll_placement_request_compare(a.value, b.value);
}
