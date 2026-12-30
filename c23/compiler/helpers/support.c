// Copies, equality and order of the types of helpers.h.
#include "helpers.h"

struct drags_refusal drags_refusal_clone(const struct drags_refusal *x) {
    return *x;
}
bool drags_refusal_equal(const struct drags_refusal *a, const struct drags_refusal *b) {
    return a->node == b->node && slice_equal(a->key, b->key) && slice_equal(a->message, b->message) && slice_equal(a->hint, b->hint);
}
int drags_refusal_compare(const struct drags_refusal *a, const struct drags_refusal *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = slice_compare(a->key, b->key);
    if (!order) order = slice_compare(a->message, b->message);
    return order ? order : slice_compare(a->hint, b->hint);
}
struct uses_uses uses_uses_clone(struct uses_uses x) {
    return x;
}
bool uses_uses_equal(struct uses_uses a, struct uses_uses b) {
    return a.value == b.value;
}
int uses_uses_compare(struct uses_uses a, struct uses_uses b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct drags_refusal_list drags_refusal_list_clone(struct drags_refusal_list x) {
    struct drags_refusal_list copy = COPY(x);
    return copy;
}
bool drags_refusal_list_equal(struct drags_refusal_list a, struct drags_refusal_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(drags_refusal_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int drags_refusal_list_compare(struct drags_refusal_list a, struct drags_refusal_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = drags_refusal_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct capability_x37 capability_x37_clone(const struct capability_x37 *x) {
    return *x;
}
bool capability_x37_equal(const struct capability_x37 *a, const struct capability_x37 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int capability_x37_compare(const struct capability_x37 *a, const struct capability_x37 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct capability_list capability_list_clone(struct capability_list x) {
    struct capability_list copy = COPY(x);
    return copy;
}
bool capability_list_equal(struct capability_list a, struct capability_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int capability_list_compare(struct capability_list a, struct capability_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
