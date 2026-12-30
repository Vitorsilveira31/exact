// web/src/route_split.rs
#include "route-split-runtime.h"
#include "field-input.h"
#include "route-modal.h"
#include "route-scroll.h"
#include "route-split.h"
#include "resources.h"
#include "routes.h"
#include "styles-ground.h"

enum { SPLIT_MINIMUM = 900 };

static bool resizable(const struct plan *plan) {
    EACH (split, plan->route_splits)
        if (split->max_pane > split->min_pane)
            return true;
    return false;
}

static bool nested(const struct plan *plan, const struct route_splits_row *parent,
                   const struct route_splits_row *child) {
    for (struct u32_option id = plan->routes.at[child->route].parent; id.some;
         id = plan->routes.at[id.value].parent)
        if (id.value == parent->route)
            return true;
    return false;
}

static bool crowded(const struct route_splits_row *parent, const struct route_splits_row *child, bool least) {
    uint32_t a = least && parent->max_pane ? parent->min_pane : parent->width;
    uint32_t b = least && child->max_pane ? child->min_pane : child->width;
    uint64_t needed = (uint64_t)a + b + 2;
    return needed > web_split_threshold(parent) && needed > web_split_threshold(child);
}

static bool overflows(const struct plan *plan) {
    EACH (parent, plan->route_splits)
        EACH (child, plan->route_splits)
            if (nested(plan, parent, child) && crowded(parent, child, true))
                return true;
    return false;
}

static const struct slice list_cover =
    TEXT("clip-path:polygon(0 0)!important;interactivity:inert!important;"
         "@supports not (interactivity:inert){:is(&,& *):not(thead,tbody,tfoot,tr,col,colgroup)"
         "{visibility:hidden!important}}");

static void cover(struct web_projection *context, struct slice selector) {
    if (context->page.hold_pages)
        web_out_of_flow(context, selector);
}

static void pane_style(struct builder *css, uint32_t threshold, uint32_t width) {
    struct slice selector = format("[data-route-list=\"{}\"][data-route-min=\"{}\"]", width, threshold);
    struct slice list = format("{}[data-route-top=false]", selector);
    struct slice top = format("{}[data-route-top=true]", selector);
    struct slice wide = format("{}:has(~[data-route-split-empty])", top);
    struct slice detail = format("{}~[data-route-top=true]:not([data-route-modal])", list);
    struct slice empty = format("{}~[data-route-split-empty]", top);
    put_format(css, "{},{},{},{}{{position:absolute!important;box-sizing:border-box!important;"
                    "min-inline-size:0!important;max-inline-size:none!important}}", list, wide, detail, empty);
    put_format(css, "{},{}{{visibility:visible;pointer-events:auto;inset-inline-start:var(--exact-col-offset,0px)!important;"
                    "inset-inline-end:auto!important;inline-size:var(--exact-col-width,{}px)!important}}",
               list, wide, width);
    put_format(css, "{}{{inset-inline-start:var(--exact-detail-offset,{}px)!important;"
                    "inset-inline-end:0!important;inline-size:auto!important}}", detail, width);
    put_format(css, "{}{{display:block!important;inset-inline-start:var(--exact-detail-offset,{}px)!important;"
                    "inset-inline-end:0!important;inline-size:auto!important}}", empty, width);
}

static void nested_style(struct builder *css, const struct route_splits_row *parent,
                         const struct route_splits_row *child) {
    struct slice root = format("[data-route-list=\"{}\"][data-route-min=\"{}\"][data-route-col=\"0\"][data-route-top=false]",
                               parent->width, web_split_threshold(parent));
    struct slice next = format("[data-route-list=\"{}\"][data-route-min=\"{}\"][data-route-col=\"1\"]",
                               child->width, web_split_threshold(child));
    struct slice list = format("{}~{}[data-route-top=false]", root, next);
    struct slice top = format("{}~{}[data-route-top=true]", root, next);
    uint64_t sum = (uint64_t)parent->width + child->width;
    struct slice width = format("{}px", child->width);
    struct slice offset = format("{}px", sum > UINT32_MAX ? UINT32_MAX : sum);
    if (crowded(parent, child, false)) {
        width = format("min({},100% - {}px)", width, (uint64_t)parent->width + 1);
        offset = format("min({},100% - 1px)", offset);
    }
    put_format(css, "{},{}:has(~[data-route-split-empty]){{inset-inline-start:var(--exact-col-offset,{}px)!important;"
                    "inline-size:var(--exact-col-width,{})!important;visibility:visible;pointer-events:auto}}",
               list, top, parent->width, width);
    put_format(css, "{}~[data-route-top=true]:not([data-route-modal]),{}~[data-route-split-empty]"
                    "{{inset-inline-start:var(--exact-detail-offset,{})!important}}", list, top, offset);
}

static void fold_style(struct builder *css, bool resize) {
    put(css, TEXT("@media (horizontal-viewport-segments:2){"
                  "[data-route-list][data-route-top=false],[data-route-list][data-route-top=true]:has(~[data-route-split-empty])"
                  "{position:absolute!important;box-sizing:border-box!important;visibility:visible;pointer-events:auto;"
                  "inset-inline:auto!important;left:env(viewport-segment-left 0 0)!important;width:env(viewport-segment-width 0 0)!important}"
                  "[data-route-list][data-route-top=false]~[data-route-top=true]:not([data-route-modal]),"
                  "[data-route-list][data-route-top=true]~[data-route-split-empty]{display:block!important;position:absolute!important;"
                  "box-sizing:border-box!important;inset-inline:auto!important;left:env(viewport-segment-left 1 0)!important;"
                  "width:env(viewport-segment-width 1 0)!important}"
                  ":dir(rtl) [data-route-list][data-route-top=false],:dir(rtl) [data-route-list][data-route-top=true]:has(~[data-route-split-empty])"
                  "{left:env(viewport-segment-left 1 0)!important;width:env(viewport-segment-width 1 0)!important}"
                  ":dir(rtl) [data-route-list][data-route-top=false]~[data-route-top=true]:not([data-route-modal]),"
                  ":dir(rtl) [data-route-list][data-route-top=true]~[data-route-split-empty]"
                  "{left:env(viewport-segment-left 0 0)!important;width:env(viewport-segment-width 0 0)!important}"
                  "[data-route-col=\"0\"][data-route-split-fold-hide]{visibility:hidden!important;pointer-events:none!important}"));
    if (resize)
        put(css, TEXT("[data-route-split-rail]{display:none!important}"));
    put_byte(css, '}');
}

static void declared_style(struct web_projection *context, struct slice sheet_not) {
    struct builder *css = &context->page.look_css;
    const struct plan *plan = context->plan;
    bool resize = resizable(plan);
    struct u32_set thresholds = {};
    EACH (split, plan->route_splits)
        u32_set_add(&thresholds, web_split_threshold(split));
    SORT(&thresholds, u32_order);
    EACH (min, thresholds) {
        struct slice list = format("[data-route-list][data-route-min=\"{}\"][data-route-top=false]{}", *min, sheet_not);
        put_format(css, "@media not (horizontal-viewport-segments:2){{@container exact-split (width<{}px){{{}{{{}}}",
                   *min, list, list_cover);
        cover(context, list);
        put_byte(css, '}');
        if (resize)
            put_format(css, "@container exact-split (min-width:{}px){{[data-route-split-detail=\"{}\"]{{"
                            "position:absolute!important;box-sizing:border-box!important;min-inline-size:0!important;"
                            "max-inline-size:none!important;inset-inline-start:var(--exact-detail-offset)!important;"
                            "inset-inline-end:0!important;inline-size:auto!important}}}}", *min, *min);
        put_byte(css, '}');
    }
    put_format(css, "@media (horizontal-viewport-segments:2){{[data-route-col=\"0\"][data-route-split-fold-hide]{{{}}}}}", list_cover);
    put(css, TEXT("}[data-route-top=false]{visibility:hidden;pointer-events:none}"
                  "[data-route-split-empty]{display:none}"
                  "[data-route-split-host],:has(>[data-exact-visit]){container:exact-split/inline-size;min-inline-size:0}"));
    if (resize)
        put(css, TEXT("[data-route-split-rail]{position:absolute;inset:0;pointer-events:none;z-index:2}"
                      "[data-route-split-sep]{position:absolute;top:0;bottom:0;inline-size:8px;margin-inline-start:-4px;"
                      "cursor:col-resize;pointer-events:auto;touch-action:none;user-select:none;-webkit-user-select:none}"
                      "[data-route-split-sep]:focus-visible{outline:2px solid currentColor;outline-offset:-2px}"));
    EACH (min, thresholds) {
        put_format(css, "@container exact-split (min-width:{}px){{", *min);
        struct u32_set widths = {};
        EACH (split, plan->route_splits)
            if (web_split_threshold(split) == *min && u32_set_add(&widths, split->width))
                pane_style(css, *min, split->width);
        struct slice_set pairs = {};
        EACH (parent, plan->route_splits) {
            EACH (child, plan->route_splits) {
                if (web_split_threshold(child) != *min || !nested(plan, parent, child))
                    continue;
                struct slice pair = format("{}:{}:{}", parent->width, web_split_threshold(parent), child->width);
                if (slice_set_add(&pairs, pair))
                    nested_style(css, parent, child);
            }
        }
        put_byte(css, '}');
    }
    fold_style(css, resize);
}

static int width_order(const void *left, const void *right) {
    double a = *(const double *)left, b = *(const double *)right;
    return (a > b) - (a < b);
}

void web_split_style(struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (!context->split)
        return;
    context->page.hold_pages &= context->page.joined_height;
    struct builder *css = &context->page.look_css;
    struct slice sheet = web_sheet_selector(context);
    struct slice except = sheet.length ? format(",:has(+[data-route-top=true]{})", sheet) : TEXT("");
    struct slice sheet_not = sheet.length ? format(":not(:has(+[data-route-top=true]{}))", sheet) : TEXT("");
    bool bound = !plan->route_splits.count && web_split_bound(plan);
    struct slice hidden = format("[data-route-top=false]:not({}[data-route-list]{})",
                                 bound ? TEXT("[data-route-width],") : TEXT(""), except);
    put_format(css, "@layer{{[data-route-top]{{transition-behavior:normal!important}}"
                    "{}{{clip-path:polygon(0 0)!important;interactivity:inert!important}}", hidden);
    cover(context, hidden);
    if (plan->route_splits.count) {
        declared_style(context, sheet_not);
        return;
    }
    struct slice covered = format("[data-route-list][data-route-top=false]{}", sheet_not);
    put_format(css, "@media (width<{}px){{{}{{{}}}", SPLIT_MINIMUM, covered, list_cover);
    cover(context, covered);
    put_format(css, "}}}}[data-route-top=false]{{visibility:hidden}}@media (min-width:{}px){{", SPLIT_MINIMUM);
    struct f64_list widths = {};
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        double width = web_split_width(plan, i);
        if (width > 0)
            PUSH(&widths, width);
    }
    SORT(&widths, width_order);
    DEDUP(&widths, width_order);
    EACH (width, widths) {
        struct slice list = format("[data-route-list=\"{}\"][data-route-top=false]", *width);
        struct slice detail = format("{}~[data-route-top=true]:not([data-route-modal])", list);
        put_format(css, "{},{}{{position:absolute!important;box-sizing:border-box!important;"
                        "min-inline-size:0!important;max-inline-size:none!important}}", list, detail);
        put_format(css, "{}{{visibility:visible;inset-inline-start:0!important;inset-inline-end:auto!important;"
                        "inline-size:{}px!important}}", list, *width);
        put_format(css, "{}{{inset-inline-start:{}px!important;inset-inline-end:0!important;inline-size:auto!important}}",
                   detail, *width);
    }
    put_byte(css, '}');
    if (bound)
        put(css, TEXT("[data-route-width]{visibility:visible;position:absolute!important;box-sizing:border-box;"
                      "inline-size:var(--route-width)!important;inset-inline-end:auto!important}"
                      "[data-route-width]~[data-route-top=true]:not([data-route-modal]){position:absolute!important;"
                      "inset-inline-start:var(--route-width)!important}[data-route-split-empty]{display:none!important}"
                      "[data-route-width][data-route-top=true]>[data-route-split-empty]{display:flex!important;"
                      "position:absolute!important;box-sizing:border-box;inset-block:0;inset-inline-start:100%;"
                      "inline-size:calc(100vw - var(--route-width))}"));
}

static struct slice pane_key(const struct web_projection *context) {
    struct json app = json_member(&context->manifest->json, TEXT("app"));
    struct json id = json_member(&app, TEXT("id"));
    struct builder seed = {};
    if (id.kind == JSON_STRING && id.string.length)
        put(&seed, id.string);
    else
        EACH (route, context->plan->routes)
            put_format(&seed, "{}:{};", plan_str(context->plan, route->name), plan_str(context->plan, route->pattern));
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    for (size_t i = 0; i < seed.length; i++) {
        hash ^= (uint8_t)built(&seed).at[i];
        hash *= UINT64_C(0x100000001b3);
    }
    uint8_t bytes[8];
    for (size_t i = 0; i < sizeof bytes; i++)
        bytes[7 - i] = hash >> (i * 8);
    return hex_text(bytes, sizeof bytes);
}

static void split_config(const struct web_projection *context, struct builder *out, bool resize) {
    const struct plan *plan = context->plan;
    struct json widths = json_object();
    uint32_t min = plan->route_splits.count ? UINT32_MAX : SPLIT_MINIMUM;
    EACH (split, plan->route_splits) {
        uint32_t threshold = web_split_threshold(split);
        if (min > threshold)
            min = threshold;
        struct slice name = plan_str(plan, plan->routes.at[split->route].name);
        struct json entry = resize ? JSON_LIST(json_u64(split->width), json_u64(threshold),
                                               json_u64(split->min_pane), json_u64(split->max_pane))
                                   : JSON_LIST(json_u64(split->width), json_u64(threshold));
        json_set(&widths, name, entry);
    }
    put_format(out, "const routeSplitMedia=matchMedia('(min-width:{}px)');", min);
    if (!plan->route_splits.count)
        return;
    put_format(out, "const routeSplits={},routeFoldMedia=matchMedia('(horizontal-viewport-segments:2)')",
               slice_replace(json_print(widths), TEXT("<"), TEXT("\\u003c")));
    if (resize)
        put_format(out, ",routeSplitKeyPrefix='exact:pane:{}:'", pane_key(context));
    put_byte(out, ';');
}

static void split_input(struct builder *out, bool panel, bool offers) {
    put(out, TEXT("function routeSettleInput(node){"));
    if (offers)
        put(out, TEXT("if(node.inert)$field.cover(node);"));
    if (panel)
        put(out, TEXT("if(node.parentElement?.getAttribute?.('role')==='tabpanel')"
                      "for(const a of node.parentElement.getAnimations?.()||[])"
                      "if(a.transitionProperty==='pointer-events'||a.transitionProperty==='interactivity')a.cancel();"));
    put(out, TEXT("for(let c=1,k=0,n=1;c&&k<=n;k++){c=0;"
                  "for(const a of node.getAnimations?.({subtree:true})||[])"
                  "if(a.transitionProperty==='interactivity'||a.transitionProperty==='pointer-events'){a.cancel();c++;}"
                  "if(c&&!k)n=node.querySelectorAll?.('*').length||0;}}"));
}

bool web_split_runtime(struct web_projection *context, struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    if (!context->split) {
        if (context->page.visit_rows) {
            bool panel = false;
            EACH (node, plan->nodes)
                panel |= slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE).value,
                                  "tabpanel");
            split_input(out, panel, web_field_offers(&context->page));
        }
        if (web_route_scroll_active(context)) {
            put(out, TEXT("const $split=(()=>{const r=document.body;"));
            web_route_scroll_runtime(context, out);
            put(out, TEXT("return{capture:routeScrollCapture,move:routeScrollMove,restore:routeScrollRestore,"
                          "stamp:routeScrollStamp,cancel:routeScrollCancel}})();"));
        }
        return true;
    }
    bool declared = plan->route_splits.count != 0, resize = resizable(plan), bound = web_split_bound(plan);
    bool modal = web_has_route_modal(plan) || web_declared_sheets(context);
    bool position = web_route_scroll_active(context);
    bool asks = false, form = false, panel = false, reader = false, inert = false;
    uint32_t tabs = 0;
    EACH (route, plan->routes) {
        tabs += route->tab && !route->notfound;
        modal |= route->presentation != ROUTE_PRESENTATION_PUSH;
    }
    EACH (row, plan->resources)
        reader |= slice_equal(plan_str(plan, plan_type(plan, row->ty)->name), PLAN_SPLIT_READ);
    for (uint32_t site = 0; site < plan->nodes.count; site++) {
        const struct nodes_row *node = &plan->nodes.at[site];
        asks |= web_split_asks(plan, site);
        form |= slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG).value, "form");
        panel |= slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE).value, "tabpanel");
        EACH (binding, sites_node_bindings(plan, node))
            inert |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_INERT);
    }
    static const char source[] = {
#embed "../../../web/src/route-split.js"
    };
    struct slice script = {source, sizeof source};
    // The inner choices must be resolved before their outer markers.
    const struct {
        struct slice key;
        bool enabled;
    } choices[] = {
        {TEXT("split-asks"), asks},
        {TEXT("split-form"), declared && form},
        {TEXT("split-tabs"), tabs >= 2},
        {TEXT("split-width"), asks || bound},
        {TEXT("split-bound"), bound},
        {TEXT("split-fold"), declared},
        {TEXT("split-reader"), reader},
        {TEXT("split-watch"), reader},
        {TEXT("split-listen-fold"), declared},
        {TEXT("split-resize"), resize},
        {TEXT("split-fit"), asks || overflows(plan)},
        {TEXT("split-decl"), declared},
        {TEXT("split-modal"), modal},
        {TEXT("split-scopes"), false},
        {TEXT("split-inert"), inert},
        {TEXT("split-embed"), web_embedded_routes(context)},
        {TEXT("split-control"), false},
        {TEXT("split-position"), position},
        {TEXT("split-reading"), false},
    };
    for (size_t i = 0; i < sizeof choices / sizeof choices[0]; i++)
        TRY(web_alternative(&script, choices[i].key, choices[i].enabled, error));
    // The C session keeps the list's bindings live even when the list is covered.
    struct slice before, after, block;
    if (!slice_split_once(script, TEXT("if(matches&&routeSplitProject){"), &before, &block)
        || !slice_split_once(block, TEXT("routeSplitShown=matches;"), &block, &after)) {
        *error = TEXT("Missing split list refresh in the route template");
        return false;
    }
    script = format("{}routeSplitShown=matches;{}", before, after);
    put(out, TEXT("const $split=(()=>{const r=document.body,routeRows=codec.routeRows;"
                  "function current(){const t=state["));
    put_format(out, "{}];return {{stack:t[1].find(a=>a[0]===t[0])[1]}}}}let nav=current();", plan->router.value);
    split_config(context, out, resize);
    split_input(out, panel, web_field_offers(&context->page));
    if (reader) {
        if (tabs >= 2)
            script = slice_replace(script, TEXT("(published&&routeTab(published.tabs,nav.tab)?.[1])??"), TEXT(""));
        put(out, TEXT("const hidden=false;function platformSample(){if(!$sample())return false;"
                      "paint(state);return true}"));
    }
    if (inert && declared)
        script = slice_replace(script, TEXT("next=next||routeSplitAuthored;"), TEXT("next=next||!!pane._exactInert;"));
    put(out, script);
    if (declared && web_embedded_routes(context))
        put(out, TEXT("routeEmbedAc.signal.addEventListener('abort',routeSplitCleanup,{once:true});"));
    if (position)
        web_route_scroll_runtime(context, out);
    if (reader)
        put(out, TEXT("routeSplitStart();"));
    put(out, TEXT("return {"));
    if (position)
        put(out, TEXT("capture:routeScrollCapture,move:routeScrollMove,restore:routeScrollRestore,"
                      "stamp:routeScrollStamp,cancel:routeScrollCancel,"));
    if (reader)
        put(out, TEXT("open:name=>routeSplitOpen(routeSplits[name]),"));
    if (bound)
        put(out, TEXT("width:routeWidth,"));
    put(out, TEXT("commit(){nav=current();for(const pane of r.querySelectorAll('[data-route-top]')){"
                  "const attrs={};"));
    if (declared)
        put(out, TEXT("attrs['data-exact-visit']=pane.dataset.exactVisit;"));
    if (modal)
        put(out, TEXT("attrs['data-route-modal']=pane.dataset.routeModal;"));
    if (inert)
        put(out, TEXT("if(pane._exactInert)attrs.inert='';"));
    put(out, TEXT("routeSplitRemember(pane,{attrs"));
    if (asks)
        put(out, TEXT(",ask:pane._exactAsk"));
    if (!declared)
        put(out, TEXT(",split:pane.dataset.routeList||pane.dataset.routeWidth"));
    put(out, TEXT("})}"));
    if (declared && position)
        put(out, TEXT("routeScrollPrevious=routeSplitPanes.slice();"));
    put(out, TEXT("routeSplitCommit()}}})();"));
    return true;
}

void web_split_commit(struct web_projection *context, struct builder *out) {
    if (context->split)
        put(out, TEXT("$split.commit();"));
}
