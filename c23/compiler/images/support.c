// Copies, equality and order of the types of images.h.
#include "images.h"

struct image_size image_size_clone(const struct image_size *x) {
    return *x;
}
bool image_size_equal(const struct image_size *a, const struct image_size *b) {
    return a->session == b->session && a->revision == b->revision && a->node == b->node && a->generation == b->generation && slice_equal(a->source, b->source) && a->width == b->width && a->height == b->height;
}
int image_size_compare(const struct image_size *a, const struct image_size *b) {
    int order = (a->session > b->session) - (a->session < b->session);
    if (!order) order = (a->revision > b->revision) - (a->revision < b->revision);
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = slice_compare(a->source, b->source);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    return order ? order : (a->height > b->height) - (a->height < b->height);
}
struct image_size_list image_size_list_clone(struct image_size_list x) {
    struct image_size_list copy = COPY(x);
    return copy;
}
bool image_size_list_equal(struct image_size_list a, struct image_size_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(image_size_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int image_size_list_compare(struct image_size_list a, struct image_size_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = image_size_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
