// The values of a router, its tabs and its entries, and reading them back. A value that does not
// have the shape the plan declares reads as no router, so the calls refuse it.
#include "router.h"
#include "../compiler/route/route.h"

// A whole number that a double holds exactly, as JavaScript reads them.
static bool integer_of(const struct value *v, uint64_t *out) {
    if (v->kind != NUMBER) return false;
    double n = v->number;
    if (!(n >= 0 && n <= 9007199254740991.0)) return false;
    uint64_t whole = (uint64_t)n;
    if ((double)whole != n) return false;
    *out = whole;
    return true;
}

static struct value text_or_empty(struct slice_option text) {
    return text_value(text.some ? text.value : TEXT(""));
}

struct value value_of_entry(struct slice_list names, const struct route_entry *e) {
    struct value *params = allocate(names.count * sizeof *params);
    for (uint32_t i = 0; i < names.count; ++i)
        params[i] = text_or_empty(route_params_get(&e->params, names.at[i]));
    struct value fields[6] = {
        number_value((double)e->id),          text_value(e->name),     text_value(e->url), text_value(e->tab),
        collect(RECORD, params, names.count), text_value(e->fragment),
    };
    return collect(RECORD, fields, 6);
}

struct value value_of_router(struct slice_list names, const struct router *r) {
    struct value *tabs = allocate(r->tabs.count * sizeof *tabs);
    for (uint32_t i = 0; i < r->tabs.count; ++i) {
        const struct tab *tab = &r->tabs.at[i];
        struct value *stack = allocate(tab->stack.count * sizeof *stack);
        for (uint32_t j = 0; j < tab->stack.count; ++j)
            stack[j] = value_of_entry(names, &tab->stack.at[j]);
        struct value pair[2] = {text_value(tab->name), collect(LIST, stack, tab->stack.count)};
        tabs[i] = collect(RECORD, pair, 2);
    }
    struct value fields[3] = {
        text_value(r->tab),
        collect(LIST, tabs, r->tabs.count),
        number_value((double)r->next),
    };
    return collect(RECORD, fields, 3);
}

// One entry of a tab's stack. Its name and parameters must be those of the URL it spells.
static bool read_entry(const struct checked_table *table, struct slice_list names, struct size_list order,
                       struct slice tab, uint64_t next, const struct value *v, struct route_entry *out) {
    if (v->kind != RECORD || count_of(v) != 6) return false;
    uint64_t id;
    if (!integer_of(item_of(v, 0), &id) || id >= next) return false;
    for (uint32_t i = 1; i <= 5; ++i)
        if (i != 4 && item_of(v, i)->kind != STRING) return false;
    struct slice entry_name = text_of(item_of(v, 1)), url = text_of(item_of(v, 2));
    struct slice entry_tab = text_of(item_of(v, 3)), fragment = text_of(item_of(v, 5));
    if (!slice_equal(entry_tab, tab)) return false;
    const struct value *values = item_of(v, 4);
    if (values->kind != RECORD || count_of(values) != names.count) return false;
    if (!url_is_canonical(url) && !slice_equal(url_canonical(url), url)) return false;

    struct match_option m = checked_table_matches_canonical(table, url);
    if (!m.some || !slice_equal(m.value.name, entry_name)) return false;
    if (route_params_len(&m.value.params) != names.count) return false;
    for (uint32_t i = 0; i < order.count; ++i) {
        struct slice_slice_pair *pair = &m.value.params.value.at[i];
        if (!slice_equal(pair->first, names.at[order.at[i]])) return false;
        const struct value *param = item_of(values, order.at[i]);
        if (param->kind != STRING || !slice_equal(text_of(param), pair->second)) return false;
    }
    *out = (struct route_entry){
        .id = id,
        .name = m.value.name,
        .url = url,
        .tab = tab,
        .params = m.value.params,
        .fragment = fragment,
    };
    return true;
}

static int compare_ids(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y;
}

// Whether two tabs have one name, or two entries have one id.
static bool repeats_tab_name(struct tab_list tabs) {
    struct slice *names = allocate(tabs.count * sizeof *names);
    for (uint32_t i = 0; i < tabs.count; ++i)
        names[i] = tabs.at[i].name;
    sort(names, tabs.count, sizeof *names, slice_order);
    for (uint32_t i = 1; i < tabs.count; ++i)
        if (slice_equal(names[i - 1], names[i])) return true;
    return false;
}

static bool repeats_entry_id(struct tab_list tabs) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < tabs.count; ++i)
        total += tabs.at[i].stack.count;
    uint64_t *ids = allocate(total * sizeof *ids);
    uint32_t next = 0;
    for (uint32_t i = 0; i < tabs.count; ++i)
        for (uint32_t j = 0; j < tabs.at[i].stack.count; ++j)
            ids[next++] = tabs.at[i].stack.at[j].id;
    sort(ids, total, sizeof *ids, compare_ids);
    for (uint32_t i = 1; i < total; ++i)
        if (ids[i - 1] == ids[i]) return true;
    return false;
}

// Reads a router value. The selected tab must be declared and hold a visit.
bool router_of_value(const struct checked_table *table, struct slice_list names, struct size_list order,
                     const struct value *v, struct router *out) {
    if (v->kind != RECORD || count_of(v) != 3) return false;
    const struct value *tab_value = item_of(v, 0), *tabs_value = item_of(v, 1), *next_value = item_of(v, 2);
    uint64_t next;
    if (tab_value->kind != STRING || tabs_value->kind != LIST || !integer_of(next_value, &next)) return false;

    struct tab_list tabs = {};
    for (uint32_t i = 0; i < count_of(tabs_value); ++i) {
        const struct value *tab = item_of(tabs_value, i);
        if (tab->kind != RECORD || count_of(tab) != 2) return false;
        const struct value *name = item_of(tab, 0), *stack = item_of(tab, 1);
        if (name->kind != STRING || stack->kind != LIST) return false;
        struct tab read = {.name = text_of(name)};
        for (uint32_t j = 0; j < count_of(stack); ++j) {
            struct route_entry entry;
            if (!read_entry(table, names, order, read.name, next, item_of(stack, j), &entry)) return false;
            PUSH(&read.stack, entry);
        }
        if (!read.stack.count || !slice_equal(read.stack.at[0].name, read.name)) return false;
        PUSH(&tabs, read);
    }
    if (repeats_tab_name(tabs) || repeats_entry_id(tabs)) return false;

    *out = (struct router){.tab = text_of(tab_value), .tabs = tabs, .next = next};
    return router_top(out) != nullptr;
}

// Reads an entry value, the first argument of `searchParam` and `fragment`.
bool entry_of_value(struct slice_list names, struct size_list order, const struct value *v,
                    struct route_entry *out) {
    if (v->kind != RECORD || count_of(v) != 6) return false;
    uint64_t id;
    const struct value *values = item_of(v, 4);
    if (!integer_of(item_of(v, 0), &id)) return false;
    for (uint32_t i = 1; i <= 5; ++i)
        if (i != 4 && item_of(v, i)->kind != STRING) return false;
    if (values->kind != RECORD || count_of(values) != names.count) return false;

    struct route_params params = route_params_new();
    for (uint32_t i = 0; i < order.count; ++i) {
        const struct value *param = item_of(values, order.at[i]);
        if (param->kind != STRING) return false;
        route_params_insert(&params, names.at[order.at[i]], text_of(param));
    }
    *out = (struct route_entry){
        .id = id,
        .name = text_of(item_of(v, 1)),
        .url = text_of(item_of(v, 2)),
        .tab = text_of(item_of(v, 3)),
        .params = params,
        .fragment = text_of(item_of(v, 5)),
    };
    return true;
}
