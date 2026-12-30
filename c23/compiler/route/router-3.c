// route/src/router.rs
#include "route.h"

static struct router_route_refusal_option_pair router_dismiss_refused(struct router r, struct slice message) {
    return (struct router_route_refusal_option_pair){r, {true, router_refusal(message)}};
}

// router.rs:234-255
bool router_traverse_back(struct router *self, uint64_t source, uint64_t destination,
                          bool (*can_leave)(void *context, uint64_t), void *context) {
    size_t index = 0;
    struct route_refusal error = {};
    if (!router_selected(self, &index, &error))
        return false;
    struct route_entry_list *stack = &self->tabs.at[index].stack;
    if (source == destination || !stack->count || stack->at[stack->count - 1].id != source)
        return false;
    // One past the last visit with the destination id, or zero when there is none.
    size_t at = stack->count;
    while (at && stack->at[at - 1].id != destination)
        at--;
    if (!at)
        return false;
    at--;
    for (size_t i = at + 1; i < stack->count; i++)
        if (!can_leave(context, stack->at[i].id))
            return false;
    stack->count = (uint32_t)(at + 1);
    return true;
}

// router.rs:650-670
struct router_route_refusal_option_pair router_dismiss_group(const struct route_table *_table,
                                                             struct router r, uint64_t modal_root_visit) {
    (void)_table;
    size_t index = 0;
    struct route_refusal error = {};
    if (!router_selected(&r, &index, &error))
        return router_dismiss_refused(r, TEXT("router has no selected tab"));
    struct route_entry_list *stack = &r.tabs.at[index].stack;
    // One past the last visit with the modal root id, or zero when there is none.
    size_t pos = stack->count;
    while (pos && stack->at[pos - 1].id != modal_root_visit)
        pos--;
    if (!pos)
        return router_dismiss_refused(r, TEXT("modal root visit not on the selected stack"));
    pos--;
    if (!pos)
        return router_dismiss_refused(r, TEXT("cannot dismiss the tab root visit"));
    stack->count = (uint32_t)pos;
    return (struct router_route_refusal_option_pair){r, {}};
}

// router.rs:816-852
bool router_validate_restored(const struct route_table *table, const struct router *router,
                              struct route_refusal *error) {
    if (router->next >= (UINT64_C(1) << 53) - 1) {
        *error = router_refusal(TEXT("restored router entry id counter out of bounds"));
        return false;
    }
    if (!router->tabs.count) {
        *error = router_refusal(TEXT("restored router has no tabs"));
        return false;
    }
    size_t index = 0;
    if (!router_selected(router, &index, error))
        return false;
    struct slice_set seen_tabs = {};
    struct u64_set seen_ids = {};
    EACH (tab, router->tabs) {
        if (!tab->stack.count) {
            *error = router_refusal(TEXT("restored router contains an empty tab stack"));
            return false;
        }
        if (!slice_set_add(&seen_tabs, tab->name)) {
            *error = router_refusal(TEXT("restored router contains duplicate tab names"));
            return false;
        }
        EACH (entry, tab->stack) {
            if (entry->id >= router->next) {
                *error = router_refusal(TEXT("restored visit id is not strictly below next"));
                return false;
            }
            if (!u64_set_add(&seen_ids, entry->id)) {
                *error = router_refusal(TEXT("restored router contains duplicate visit ids"));
                return false;
            }
            if (!url_is_canonical(entry->url)) {
                *error = router_refusal(TEXT("restored visit url is not canonical"));
                return false;
            }
            struct size_route_params_pair_option found = route_table_match_index(table, entry->url);
            if (!found.some) {
                *error = router_refusal(TEXT("restored visit url matches no route"));
                return false;
            }
            if (!slice_equal(table->routes.at[found.value.first].name, entry->name)
                || !route_params_equal(&found.value.second, &entry->params)) {
                *error = router_refusal(TEXT("restored visit does not match declared route"));
                return false;
            }
        }
    }
    return true;
}
