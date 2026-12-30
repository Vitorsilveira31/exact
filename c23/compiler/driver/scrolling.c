// contract/cli/src/scrolling.rs
#include "scrolling.h"
#include "ios-presenter.h"

struct scroll_finding {
    struct admission_site site;
    struct slice key;
};
LIST(scroll_findings, struct scroll_finding);

struct scroll_inspection {
    bool admitted;
    struct slice error;
    struct slice_size_map missing;
    struct scroll_findings sites;
    struct slice_list presenter;
};

struct scroll_target {
    struct core_plan_links_admission_host_pair links;
    const struct source_map *map;
    bool presenter;
};

static struct support_lower_option lookup(void *context, struct slice key) {
    const struct scroll_target *target = context;
    return core_plan_links_target_lookup(target->links.first, target->links.second, key);
}

static void report(void *context, struct admission_site site, struct slice key) {
    struct scroll_findings *findings = context;
    PUSH(findings, {site, key});
}

static struct scroll_inspection inspect(struct scroll_target *target, const struct plan *plan) {
    struct scroll_inspection result = {};
    struct code_scan scan = {};
    struct plan_view input = {.plan = plan};
    struct vm_admission admission = {};
    result.admitted = admission_support_inspect_selected(input, lookup, target, target->links.second,
                                                          &scan, target->links.first, report, &result.sites,
                                                          &admission, &result.error);
    result.missing = admission.missing;
    // Android presenter checks distinguish controls, media and frames. Switching
    // between the two box types can affect only the engine's findings there.
    if (target->presenter && target->links.second == ADMISSION_HOST_UI_KIT)
        result.presenter = ios_scroll_refusals(plan, target->map, result.admitted && !result.missing.count);
    return result;
}

// Counts alone cannot distinguish a refusal which moved to a different child.
static bool unchanged(const struct scroll_inspection *a, const struct scroll_inspection *b) {
    if (a->admitted != b->admitted || !slice_equal(a->error, b->error)
        || !slice_size_map_equal(a->missing, b->missing)
        || !slice_list_equal(a->presenter, b->presenter) || a->sites.count != b->sites.count)
        return false;
    for (uint32_t i = 0; i < a->sites.count; i++) {
        const struct scroll_finding *x = &a->sites.at[i], *y = &b->sites.at[i];
        if (!admission_site_equal(x->site, y->site) || !slice_equal(x->key, y->key))
            return false;
    }
    return true;
}

static void select_batch(struct scroll_target *target, struct plan *plan, const uint32_t *nodes,
                         size_t count, const struct scroll_inspection *original) {
    for (size_t i = 0; i < count; i++)
        plan->nodes.at[nodes[i]].node_type = GENERATED_NODE_TYPE_SCROLL_VIEW;
    struct scroll_inspection next = inspect(target, plan);
    if (unchanged(original, &next))
        return;
    for (size_t i = 0; i < count; i++)
        plan->nodes.at[nodes[i]].node_type = GENERATED_NODE_TYPE_VIEW;
    if (count > 1) {
        size_t half = count / 2;
        select_batch(target, plan, nodes, half, original);
        select_batch(target, plan, nodes + half, count - half, original);
    }
}

void select_native_scroll_views(struct slice host, struct plan *plan, const struct source_map *map,
                                bool presenter) {
    if (!map || !map->sites || !map->sites->scroll_boxes.count || !slice_in(host, "ios", "android"))
        return;
    struct u32_list nodes = map->sites->scroll_boxes;
    struct scroll_target target = {scrolling_target_links(host, plan), map, presenter};
    struct scroll_inspection original = inspect(&target, plan);
    select_batch(&target, plan, nodes.at, nodes.count, &original);
}
