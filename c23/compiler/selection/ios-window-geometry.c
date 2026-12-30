// apple/tool/src/build/window_hooks.rs and apple/tool/src/selection.rs
#include "ios-features.h"
#include "../apple/apple.h"

static bool reads_region(void *, uint16_t, struct plan_code, struct slice text) {
    if (slice_contains(text, TEXT("viewport-segment-")) || slice_contains(text, TEXT("env(-exact-")))
        return true;
    EACH (region, REGION_ALL)
        if (slice_contains(text, region_prefix(*region)))
            return true;
    return false;
}

static bool fold_environment(const struct plan *plan) {
    if (plan->route_splits.count || ios_listens(plan, EVENT_KIND_KEYBOARDGEOMETRYCHANGE))
        return true;
    struct slice_list traits = TEXTS(
        TEXT("screenReader"), TEXT("prefersReducedMotion"), TEXT("prefersReducedTransparency"),
        TEXT("prefersContrast"), TEXT("differentiateWithoutColor"), TEXT("showBorders"),
        TEXT("prefersColorScheme"), TEXT("devicePosture"), TEXT("horizontalViewportSegments"),
        TEXT("verticalViewportSegments"), TEXT("segments"), TEXT("keyboardHeight"));
    return geometry_reads_resource(plan, TEXT("exactViewport"), traits)
        || inset_readers_style_reads(plan, reads_region, nullptr);
}

void ios_feature_geometry(struct ios_links *h) {
    const struct plan *plan = h->plan;
    struct ios_owner *o = &h->owner;
    bool reloadable = h->resident || o->reloadable;
    o->document_regions |= reloadable;
    o->reloadable = reloadable && !h->canvas;
    o->scroll_geometry |= o->reloadable;
    o->view_geometry |= o->reloadable;
    h->fold_env = o->enabled || h->resident || o->view_geometry || fold_environment(plan);
    h->viewport = h->fold_env || o->scroll_geometry || ios_prop(plan, GENERATED_PROP_ID_VIEWPORT_FIT)
        || geometry_reads_resource(plan, TEXT("exactGeometry"), TEXTS(TEXT("observations")))
        || geometry_reads_resource(plan, TEXT("exactViewport"),
            TEXTS(TEXT("safeAreaTop"), TEXT("safeAreaRight"), TEXT("safeAreaBottom"), TEXT("safeAreaLeft")));
}
