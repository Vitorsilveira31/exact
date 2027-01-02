// session/verify/src/urls.rs (LLP 1172 P10).
#include "urls.h"
#include "../../location/location.h"

static size_t url_row_index(const struct plan *plan, struct slice name) {
    for (size_t i = 0; i < plan->routes.count; i++)
        if (slice_equal(plan_str(plan, plan->routes.at[i].name), name))
            return i;
    return SIZE_MAX;
}

static struct verify_url_visit url_visit(const struct plan *plan,
                                         const struct route_entry *entry,
                                         size_t index, size_t row_index) {
    struct slice pattern = plan_str(plan, plan->routes.at[row_index].pattern);
    struct verify_url_param *params = allocate((pattern.length + 1) * sizeof *params);
    uint32_t count = 0;
    size_t at = 0;
    while (at < pattern.length) {
        while (at < pattern.length && pattern.at[at] == '/')
            at++;
        size_t end = at;
        while (end < pattern.length && pattern.at[end] != '/')
            end++;
        if (end > at && pattern.at[at] == ':') {
            struct slice name = slice_to(slice_from(pattern, at + 1), end - at - 1);
            struct slice value = TEXT("");
            for (uint32_t p = 0; p < entry->params.value.count; p++)
                if (slice_equal(entry->params.value.at[p].first, name)) {
                    value = entry->params.value.at[p].second;
                    break;
                }
            params[count++] = (struct verify_url_param){name, value};
        }
        at = end;
    }
    return (struct verify_url_visit){
        .stack_index = index,
        .name = entry->name,
        .params = params,
        .param_count = count,
    };
}

bool verify_url_location_make(const struct plan *plan, const struct router *router,
                              struct slice url, struct verify_url_location *out,
                              struct slice *error) {
    size_t tab_index = SIZE_MAX;
    const struct tab *tab = nullptr;
    for (size_t i = 0; i < router->tabs.count; i++)
        if (slice_equal(router->tabs.at[i].name, router->tab)) {
            tab_index = i;
            tab = &router->tabs.at[i];
            break;
        }
    if (!tab) {
        *error = TEXT("the router has no selected tab");
        return false;
    }
    if (!tab->stack.count) {
        *error = TEXT("the router has no top visit");
        return false;
    }
    const struct route_entry *top = &tab->stack.at[tab->stack.count - 1];
    size_t leaf_row = url_row_index(plan, top->name);
    if (leaf_row == SIZE_MAX) {
        *error = TEXT("the top visit has no route declaration");
        return false;
    }
    const struct routes_row *row = &plan->routes.at[leaf_row];
    struct verify_url_location location = {
        .url = url,
        .tab = tab->name,
        .tab_index = tab_index,
        .leaf = url_visit(plan, top, tab->stack.count - 1, leaf_row),
        .query_count = plan->query_params.count,
    };
    location.query = allocate(location.query_count * sizeof *location.query);
    for (uint32_t i = 0; i < location.query_count; i++) {
        struct slice name = plan_str(plan, plan->query_params.at[i].name);
        location.query[i] =
            (struct verify_url_param){name, url_search_param_url(top->url, name)};
    }
    size_t parent_count = 0;
    struct u32_option parent = row->parent;
    while (parent.some) {
        if (parent.value >= plan->routes.count) {
            *error = TEXT("route parent index is outside the plan");
            return false;
        }
        parent_count++;
        parent = plan->routes.at[parent.value].parent;
    }
    location.parent_count = (uint32_t)parent_count;
    location.parents = allocate(parent_count * sizeof *location.parents);
    location.parent_present = allocate(parent_count * sizeof *location.parent_present);
    size_t below_end = tab->stack.count - 1;
    parent = row->parent;
    for (size_t i = 0; i < parent_count; i++) {
        const struct routes_row *parent_row = &plan->routes.at[parent.value];
        struct slice name = plan_str(plan, parent_row->name);
        size_t found = SIZE_MAX;
        for (size_t j = below_end; j > 0; j--)
            if (slice_equal(tab->stack.at[j - 1].name, name)) {
                found = j - 1;
                break;
            }
        location.parent_present[i] = found != SIZE_MAX;
        if (found != SIZE_MAX) {
            location.parents[i] =
                url_visit(plan, &tab->stack.at[found], found, parent.value);
            below_end = found;
        }
        parent = parent_row->parent;
    }
    *out = location;
    return true;
}

static bool url_params_equal(const struct verify_url_param *a, uint32_t ac,
                             const struct verify_url_param *b, uint32_t bc) {
    if (ac != bc)
        return false;
    for (uint32_t i = 0; i < ac; i++)
        if (!slice_equal(a[i].name, b[i].name) || !slice_equal(a[i].value, b[i].value))
            return false;
    return true;
}

static bool url_visit_equal(const struct verify_url_visit *a, const struct verify_url_visit *b) {
    return slice_equal(a->name, b->name)
           && url_params_equal(a->params, a->param_count, b->params, b->param_count);
}

bool verify_url_location_equal(const struct verify_url_location *left,
                               const struct verify_url_location *right) {
    if (!slice_equal(left->url, right->url) || !slice_equal(left->tab, right->tab)
        || !url_visit_equal(&left->leaf, &right->leaf)
        || left->parent_count != right->parent_count
        || !url_params_equal(left->query, left->query_count, right->query, right->query_count))
        return false;
    for (uint32_t i = 0; i < left->parent_count; i++)
        if (left->parent_present[i] != right->parent_present[i]
            || (left->parent_present[i]
                && !url_visit_equal(&left->parents[i], &right->parents[i])))
            return false;
    return true;
}

bool verify_url_location_difference(const struct verify_url_location *live,
                                    const struct verify_url_location *cold,
                                    struct slice router_slot,
                                    struct verify_url_difference *out) {
    struct verify_url_difference result = {};
    struct builder path = {};
    if (!slice_equal(live->tab, cold->tab)) {
        put_format(&path, "{}.tab", router_slot);
        result = (struct verify_url_difference){built(&path), cold->tab, true};
    } else if (!slice_equal(live->leaf.name, cold->leaf.name)) {
        put_format(&path, "{}.tabs.{}.stack.{}.name", router_slot, live->tab_index,
                   live->leaf.stack_index);
        result = (struct verify_url_difference){built(&path), cold->leaf.name, true};
    } else {
        for (uint32_t i = 0; i < live->parent_count && !result.has_assertion; i++)
            if (!live->parent_present[i] && cold->parent_present[i]) {
                put_format(&path, "{}.tabs.{}.stack.{}.name", router_slot, live->tab_index,
                           live->leaf.stack_index);
                result = (struct verify_url_difference){built(&path), cold->parents[i].name, true};
            }
        for (uint32_t i = 0; i < live->parent_count && !result.has_assertion; i++) {
            if (!live->parent_present[i] || !cold->parent_present[i])
                continue;
            const struct verify_url_visit *a = &live->parents[i], *b = &cold->parents[i];
            for (uint32_t p = 0; p < a->param_count && p < b->param_count; p++)
                if (!slice_equal(a->params[p].value, b->params[p].value)) {
                    put_format(&path, "{}.tabs.{}.stack.{}.params.{}", router_slot,
                               live->tab_index, a->stack_index, a->params[p].name);
                    result = (struct verify_url_difference){built(&path), b->params[p].value, true};
                    break;
                }
        }
        for (uint32_t p = 0; p < live->leaf.param_count && !result.has_assertion; p++)
            if (p < cold->leaf.param_count
                && !slice_equal(live->leaf.params[p].value, cold->leaf.params[p].value)) {
                put_format(&path, "{}.tabs.{}.stack.{}.params.{}", router_slot, live->tab_index,
                           live->leaf.stack_index, live->leaf.params[p].name);
                result = (struct verify_url_difference){
                    built(&path), cold->leaf.params[p].value, true};
            }
        if (!result.has_assertion
            && (!slice_equal(live->url, cold->url)
                || !url_params_equal(live->query, live->query_count, cold->query,
                                     cold->query_count))) {
            put_format(&path, "{}.tabs.{}.stack.{}.url", router_slot, live->tab_index,
                       live->leaf.stack_index);
            result = (struct verify_url_difference){built(&path), cold->url, true};
        }
    }
    *out = result;
    return result.has_assertion;
}
