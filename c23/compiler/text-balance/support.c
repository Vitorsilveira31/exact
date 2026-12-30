// Copies, equality and order of the types of text-balance.h.
#include "text-balance.h"

struct text_balance_balance text_balance_balance_clone(const struct text_balance_balance *x) {
    struct text_balance_balance copy = *x;
    copy.greedy = size_list_clone(copy.greedy);
    copy.previous = f64_list_clone(copy.previous);
    copy.current = f64_list_clone(copy.current);
    copy.parents = size_list_list_clone(copy.parents);
    return copy;
}
bool text_balance_balance_equal(const struct text_balance_balance *a, const struct text_balance_balance *b) {
    return size_list_equal(a->greedy, b->greedy) && a->width == b->width && a->count == b->count && f64_list_equal(a->previous, b->previous) && f64_list_equal(a->current, b->current) && size_list_list_equal(a->parents, b->parents) && a->line == b->line && a->end == b->end && a->start == b->start && a->chunk_remaining == b->chunk_remaining && a->measuring == b->measuring;
}
int text_balance_balance_compare(const struct text_balance_balance *a, const struct text_balance_balance *b) {
    int order = size_list_compare(a->greedy, b->greedy);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = (a->count > b->count) - (a->count < b->count);
    if (!order) order = f64_list_compare(a->previous, b->previous);
    if (!order) order = f64_list_compare(a->current, b->current);
    if (!order) order = size_list_list_compare(a->parents, b->parents);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->chunk_remaining > b->chunk_remaining) - (a->chunk_remaining < b->chunk_remaining);
    return order ? order : (a->measuring > b->measuring) - (a->measuring < b->measuring);
}
static struct size_list_option text_balance_balance_as_balance_search__poll(void *self, struct job_budget *budget, struct f64_option (*measure)(void *context, size_t, size_t, struct job_budget *), void *measure_context);

static struct size_list_option text_balance_balance_as_balance_search__poll(void *self, struct job_budget *budget, struct f64_option (*measure)(void *context, size_t, size_t, struct job_budget *), void *measure_context) {
    return text_balance_balance_poll(self, budget, measure, measure_context);
}

struct balance_search text_balance_balance_as_balance_search(const struct text_balance_balance *self) {
    return (struct balance_search){
        .self = (void *)self,
        .poll = text_balance_balance_as_balance_search__poll,
    };
}
