// engine/core-plan/src/lists.rs
#include "core-plan.h"

// lists.rs:548-623
bool lists_options_read(const struct plan *p, uint32_t id, enum admission_host host, struct follow follow,
                        struct lists_options *out, struct slice *error) {
    struct lists_options opt = {.estimate = 32.0, .initial = 0, .margin = margin_default()};
    struct size_option initial = {};
    EACH (b, lists_bindings(p, id)) {
        if (b->kind != BINDING_KIND_PROP)
            continue;
        struct generated_prop_id_option prop_id = generated_prop_id_from_wire(b->id);
        if (!prop_id.some)
            continue;
        enum generated_prop_id prop = prop_id.value;
        struct plan_code expr = b->expr;
        switch (prop) {
        case GENERATED_PROP_ID_ESTIMATED_ITEM_HEIGHT:
            TRY(lists_estimate_expr(p, b->expr, &expr, error));
            break;
        case GENERATED_PROP_ID_INITIAL_ITEM_COUNT:
        case GENERATED_PROP_ID_REACH_MARGIN:
        case GENERATED_PROP_ID_SCROLL_FOLLOW_END:
        case GENERATED_PROP_ID_SCROLL_START:
            break;
        default:
            continue;
        }
        struct u8_list bytes = plan_code_at(p, expr);
        struct code_scan scan = {};
        struct code_value literal = {};
        struct expression_error literal_error = {};
        bool literal_ok = code_scan_literal(&scan, bytes, &literal, &literal_error);
        bool number = literal_ok && literal.kind == CODE_VALUE_NUMBER;
        switch (prop) {
        case GENERATED_PROP_ID_ESTIMATED_ITEM_HEIGHT: {
            if (!number || !(isfinite(literal.number) && literal.number > 0.0)) {
                *error = TEXT("list.estimate");
                return false;
            }
            double units = literal.number * 64.;
            if (!vocab_f64_fract_is_zero(units) || units > (double)INT32_MAX) {
                *error = TEXT("list.estimate-precision");
                return false;
            }
            opt.estimate = literal.number;
            break;
        }
        case GENERATED_PROP_ID_INITIAL_ITEM_COUNT:
            if (!number || !vocab_f64_fract_is_zero(literal.number)
                || !(literal.number >= 1.0 && literal.number <= 64.0)) {
                *error = TEXT("list.initial-count");
                return false;
            }
            initial = (struct size_option){true, (size_t)literal.number};
            break;
        case GENERATED_PROP_ID_REACH_MARGIN: {
            struct margin_option margin = {};
            if (literal_ok && literal.kind == CODE_VALUE_STR)
                margin = margin_parse(plan_str(p, literal.str));
            if (!margin.some) {
                *error = TEXT("list.reach-margin");
                return false;
            }
            opt.margin = margin.value;
            break;
        }
        case GENERATED_PROP_ID_SCROLL_FOLLOW_END:
            if (literal_ok && literal.kind == CODE_VALUE_BOOL) {
                opt.follow_end = literal.bool_;
            } else if (!literal_ok
                       && (host == ADMISSION_HOST_APP_KIT
                           || (host == ADMISSION_HOST_PORTABLE && !EXACT_WASM))) {
                // Admission proves the expression in the list's scope (Check), or the mounted
                // window resolves its admitted body (Mount).
                if (follow.kind == FOLLOW_CHECK) {
                    struct slice lower_error = {};
                    struct core_eval_step_list steps = {};
                    if (!follow.check.first(p, plan_node(p, id).arm, *b)
                        || !follow.check.second(bytes, &steps, &lower_error)) {
                        *error = TEXT("list.follow-end");
                        return false;
                    }
                    opt.follow_reader = nullptr;
                } else {
                    struct core_eval_step_list body = {};
                    struct slice resolve_error = {};
                    if (!mounted_bodies_resolve(follow.mount, p, expr, &body, &resolve_error)) {
                        *error = TEXT("list.follow-end");
                        return false;
                    }
                    opt.follow_reader = BOX((struct follow_reader){.body = body});
                }
            } else {
                *error = TEXT("list.follow-end");
                return false;
            }
            break;
        case GENERATED_PROP_ID_SCROLL_START:
            if (literal_ok && literal.kind == CODE_VALUE_STR)
                opt.start_end = slice_is(plan_str(p, literal.str), "end");
            break;
        default:
            break;
        }
    }
    if (initial.some) {
        opt.initial = initial.value;
    } else {
        double rows = ceil(512.0 / opt.estimate);
        opt.initial = (size_t)(rows < 1.0 ? 1.0 : rows > 16.0 ? 16.0 : rows);
    }
    *out = opt;
    return true;
}

struct every_value_call {
    bool (*allows)(void *context, const struct plan_value *);
    void *context;
};

static bool every_value_add(void *context, struct plan_value value) {
    struct every_value_call *call = context;
    return call->allows(call->context, &value);
}

static bool column_direction(void *context, const struct plan_value *value) {
    (void)context;
    struct slice_option text = plan_value_as_str(value);
    return text.some && (slice_is(text.value, "column") || slice_is(text.value, "column-reverse"));
}

// lists.rs:626-631
bool lists_every_value(const struct plan *p, struct bindings_row b,
                       bool (*allows)(void *context, const struct plan_value *), void *context) {
    struct plan_value_option literal = computed_literal_value(p, b);
    if (literal.some)
        return allows(context, &literal.value);
    struct every_value_call call = {allows, context};
    return code_closed_values(p, b, every_value_add, &call);
}

// lists.rs:633-635
struct bindings_row_option lists_style(const struct plan *p, uint32_t id, enum generated_style_id key) {
    EACH (b, lists_bindings(p, id)) {
        if (bindings_row_is_style(*b, key))
            return (struct bindings_row_option){true, *b};
    }
    return (struct bindings_row_option){};
}

// lists.rs:637-640
struct f64_option lists_fixed(const struct plan_value *v) {
    struct f64_option number = plan_value_as_number(v);
    if (number.some)
        return number;
    struct slice_option text = plan_value_as_str(v);
    struct slice rest = {};
    double value = 0;
    if (!text.some || !slice_strip_suffix(text.value, TEXT("px"), &rest) || !slice_f64(rest, &value))
        return (struct f64_option){};
    return (struct f64_option){true, value};
}

// lists.rs:642-648
bool lists_horizontal_direction(const struct plan *p, uint32_t id) {
    struct bindings_row_option flex = lists_style(p, id, GENERATED_STYLE_ID_FLEX_DIRECTION);
    return !(flex.some && lists_every_value(p, flex.value, column_direction, nullptr));
}

// lists.rs:650-653
struct bindings_row_option lists_unique_style_binding(const struct plan *p, uint32_t id,
                                                      enum generated_style_id key) {
    struct bindings_row_option only = {};
    EACH (b, lists_bindings(p, id)) {
        if (!bindings_row_is_style(*b, key))
            continue;
        if (only.some)
            return (struct bindings_row_option){};
        only = (struct bindings_row_option){true, *b};
    }
    return only;
}

// lists.rs:656-665
/// The keyed regions for which mount installs a window renderer.
struct u32_u32_pair_list lists_window_regions(const struct plan *p, const struct core_plan_links *links) {
    bool contextual = theme_contextual(*links);
    struct u32_u32_pair_list out = {};
    for (uint32_t i = 0; i < p->regions.count; i++) {
        struct u32_option parent = p->regions.at[i].parent;
        if (!parent.some)
            continue;
        uint32_t id = parent.value;
        if (lists_enabled(p, id) && !(contextual && lists_fallback_eager(p, id, links)))
            PUSH(&out, ((struct u32_u32_pair){i, id}));
    }
    return out;
}

// lists.rs:669-701
// Rows replay their nested arms and any fills supplied there. A component
// called in a row starts a new call, so its own outlets have a live slot link.
struct u32_option_list lists_window_arms(const struct plan *p, const struct core_plan_links *links,
                                         struct u32_set *filled) {
    struct u32_u32_pair_list pending = {};
    EACH (region, lists_window_regions(p, links))
        EACH (arm, arms_range_iter(p->regions.at[region->first].arms))
            PUSH(&pending, ((struct u32_u32_pair){*arm, region->second}));
    if (!pending.count)
        return (struct u32_option_list){};
    struct u32_list *children = allocate(p->arms.count * sizeof *children);
    for (uint32_t i = 0; i < p->regions.count; i++) {
        const struct regions_row *r = &p->regions.at[i];
        if (r->arm.some)
            EXTEND(&children[r->arm.value], arms_range_iter(r->arms));
    }
    EACH (fill, components_component_fills(p)) {
        u32_set_add(filled, fill->first->def);
        if (fill->first->arm.some)
            PUSH(&children[fill->first->arm.value], fill->second);
    }
    struct u32_option *windows = allocate(p->arms.count * sizeof *windows);
    struct u32_u32_pair *top;
    while ((top = POP(&pending))) {
        struct u32_u32_pair item = *top;
        if (!windows[item.first].some) {
            windows[item.first] = (struct u32_option){true, item.second};
            EACH (child, children[item.first])
                PUSH(&pending, ((struct u32_u32_pair){*child, item.second}));
        }
    }
    return (struct u32_option_list){windows, p->arms.count, p->arms.count};
}

// lists.rs:703-797
static struct admission_site node_site(uint32_t id) {
    return (struct admission_site){ADMISSION_SITE_NODE, .node = id};
}

static bool has_enabled_ancestor(const struct plan *p, uint32_t id) {
    EACH (ancestor, lists_ancestors(p, id)) {
        if (lists_enabled(p, *ancestor))
            return true;
    }
    return false;
}

static bool has_reach_handler(const struct plan *p, struct handlers_range handlers) {
    EACH (handler, handlers_range_iter(handlers)) {
        enum event_kind event = plan_handler(p, *handler)->event;
        if (event == EVENT_KIND_REACHSTART || event == EVENT_KIND_REACHEND)
            return true;
    }
    return false;
}

void lists_inspect(const struct plan *p, uint32_t id, struct core_plan_links links, enum admission_host host,
                   bool (*fixed_children)(void *context, size_t, size_t), void *fixed_children_context,
                   void (*count)(void *context, struct slice, struct admission_site), void *count_context) {
    struct nodes_row n = plan_node(p, id);
    bool list = n.node_type == GENERATED_NODE_TYPE_LIST;
    bool virtualized = list && lists_enabled(p, id);
    if (virtualized && (links.property_mask & LINKS_WINDOWS) == 0) {
        count(count_context, TEXT("list.window-unlinked"), node_site(id));
        return;
    }
    if (virtualized && lists_selection(p, &n).some
        && ((host != ADMISSION_HOST_UI_KIT && host != ADMISSION_HOST_APP_KIT
             && host != ADMISSION_HOST_PORTABLE)
            || !CORE_PLAN_LIST_SELECTION))
        count(count_context, LIST_SELECTION, node_site(id));
    if (!virtualized) {
        EACH (binding, lists_binding_sites(p, id)) {
            if (!(list && lists_sets_virtualized(p, binding->second, false))) {
                struct slice_option name = lists_window_option(binding->second);
                if (name.some)
                    count(count_context, format("value.prop.{}", name.value), binding->first);
            }
        }
        bool web = host == ADMISSION_HOST_PORTABLE && links.style_column.some
                   && links.style_column.value == METRICS_COLUMN_WEB;
        if (sites_handles(p, &n, EVENT_KIND_REORDERDROP)) {
            bool reorder_ok =
                (SECTION_REORDER
                 && (web
                     || (admission_host_uikit_viewport(host, links.style_column) && lists_is_grouped(p, &n))))
                || (TILE_REORDER && admission_host_presenter(host) == ADMISSION_HOST_ANDROID_CANVAS
                    && lists_is_tile_grid(p, id));
            if (!reorder_ok)
                count(count_context, TEXT("list.section-reorder"), node_site(id));
        }
        if (has_reach_handler(p, n.handlers))
            count(count_context, TEXT("list.edge-without-window"), node_site(id));
    }
    if (!list)
        return;
    bool img = IMAGE_NODES || (links.property_mask & IMAGES) != 0;
    geometry_box_shape(p, id, virtualized, count, count_context);
    geometry_row_geometry(p, id, virtualized, img, links.styles, fixed_children, fixed_children_context,
                          count, count_context);
    if (!virtualized)
        return;
    struct follow follow = {.kind = FOLLOW_CHECK, .check = {scalar_boolean_choice, links.body.lower}};
    struct lists_options options = {};
    struct slice refusal = {};
    if (!lists_options_read(p, id, host, follow, &options, &refusal))
        count(count_context, refusal, node_site(id));
    struct slice_option row_error = {};
    if (!links.regions.some || !links.regions.value.kept.some) {
        row_error = (struct slice_option){true, TEXT("list.window-content")};
    } else {
        struct u32_u32_pair rows = {};
        struct slice error = {};
        if (!geometry_single_row_template(p, id, &rows, &error))
            row_error = (struct slice_option){true, error};
    }
    if (row_error.some)
        count(count_context, row_error.value, node_site(id));
    if (has_enabled_ancestor(p, id))
        count(count_context, TEXT("list.nested-window"), node_site(id));
    if (!theme_contextual(links)) {
        bool vertical = lists_places_vertical_padding(host, &links);
        EACH (binding, lists_binding_sites(p, id)) {
            if (lists_unsupported_window_inset(p, binding->second, vertical))
                count(count_context, TEXT("list.window-insets"), binding->first);
            struct slice_option gap = lists_window_policy_gap(p, binding->second, lists_places_end(host));
            if (gap.some)
                count(count_context, gap.value, binding->first);
        }
    }
}

// lists.rs:799-813
void lists_repair(struct slice_size_map missing, struct builder *reason) {
    if (slice_size_map_has(missing, TEXT("list.window-slot")))
        put(reason, TEXT(". Use an eager list when a row renders the enclosing component’s children"));
    EACH (repair, lists_repairs()) {
        if (slice_size_map_has(missing, repair->first)) {
            put(reason, TEXT(". "));
            put(reason, repair->second);
        }
    }
}

// lists.rs:820-873
static const struct slice_slice_pair REPAIR_TABLE[] = {
    {TEXT("list.section-reorder"), TEXT("Use a flat virtualized list, or remove reorderdrop and reorderFor")},
#if !EXACT_CORE_PRODUCT
    {TEXT("resources.repeated-stream"),
     TEXT("Only the web can open a module stream for each row, or for each visit to a screen in an `outlet`. "
          "Declare this resource in the root component, without `pages`. `provide` its value there and "
          "`inject` it in the screen, or pass it to the row as a prop")},
    {TEXT("prop.typeSelect"),
     TEXT("Remove `-exact-type-select` and use visible search text outside macOS workspace tables")},
    {TEXT("prop.writingSuggestions"),
     TEXT("Only the web, iOS and macOS read `writingsuggestions`. Omit it from this entry. "
          "`spellcheck` and `autocorrect` work here.")},
    {TEXT("handlers.file-error"), TEXT("Remove `error` from the `input type=\"file\"`. Only Linux reports a "
                                       "failed import to the app so far. "
                                       "iOS and macOS tell the person that the files could not be copied")},
    {TEXT("prop.textAxis"),
     TEXT("Only Android wraps the text of an `input` so far. Omit `-exact-text-axis` and `field-sizing` from "
          "this entry. To show the whole value, put a `text` with the same value, `width=\"100%\"` and "
          "`overflow-wrap=\"break-word\"` below the input.")},
    {TEXT("handlers.event.pointercancel"),
     TEXT("The web and Windows report `pointercancel`, and Linux on an `input` with `type=\"range\"`. "
          "On macOS a cancelled press ends with `pointerup`. To show a preview while a person drags a range "
          "on "
          "this host, compare the value from its `input` with the value from its last `change`")},
    {TEXT("handlers.pointer-target"),
     TEXT("Linux reports `pointerdown`, `pointerup` and `pointercancel` only on an `input` with "
          "`type=\"range\"`. For a tap on another element use `press`, and for a hold use `longpress`")},
    {LIST_SELECTION,
     TEXT(
         "Remove `bind` and toggle selected IDs in app state, or build a virtualized list for iOS or macOS")},
#endif
    {TEXT("list.window-unlinked"), TEXT("Regenerate the product links with the virtual-window entry")},
    {TEXT("list.window-content"), TEXT("Give the virtualized list one keyed loop as its only content")},
    {TEXT("list.row-root"),
     TEXT("Give each windowed row one flow root and put its conditional content inside it")},
    {TEXT("list.nested-window"), TEXT("Use an eager list inside a windowed row")},
    {TEXT("list.intrinsic-row-height"),
     TEXT("Give the measured text or its enclosing row a definite row height")},
    {TEXT("list.grouped-cells"), TEXT("Use an ungrouped list or select the grouped-cell host")},
    {TEXT("list.scroll-overflow"), TEXT("Use auto, scroll or hidden vertical overflow on the eager list so "
                                        "the layout supplies its scroll extent")},
    {TEXT("list.eager-cross-size"),
     TEXT(
         "Give the list a positive fixed width, let it fill a root flex row with `flex=1` or "
         "`width=\"100%\"`, or give its keyed block row a positive minimum width without horizontal margins, "
         "translation or scaling")},
    {TEXT("list.content-alignment"), TEXT("Start the list content at its block start instead of aligning "
                                          "overflowing rows to the center or end")},
    {TEXT("list.collapsing-margin"),
     TEXT("Put the vertical spacing inside the row or use a flex parent to contain the list margin")},
    {TEXT("list.window-flex-percentage-height"),
     TEXT("Give the flex row a fixed height or its descendants fixed height bounds")},
    {TEXT("list.row-percentage-height"),
     TEXT(
         "Use fixed heights and limits. A single leaf can fill a fixed-height column in block flow with "
         "height "
         "100% and no padding or borders. For a block view, use a fixed block parent without vertical "
         "padding or "
         "borders and a percentage that lands on the 1/64-point grid in every branch. Omit min-height and "
         "max-height on the parent or column, or set each to the same literal length as height. A horizontal "
         "flex strip allows 100% through definite boxes")},
    {TEXT("list.row-percentage-inset"),
     TEXT("Give vertical padding and margins inside the row fixed point lengths")},
    {TEXT("list.row-image"),
     TEXT("Use a row with supported content until image layout and publication are available")},
    {TEXT("list.row-margin"), TEXT("Give the outer row nonnegative fixed vertical margins")},
    {TEXT("list.row-flex-basis"),
     TEXT("Give the outer row a fixed height and leave its flex basis automatic")},
    {TEXT("list.row-position"), TEXT("Keep the outer row in normal flow and position content inside it")},
    {TEXT("list.root-inset"), TEXT("Place the list inside a positioned container and move that container")},
    {TEXT("list.root-direction"), TEXT("Put the right-to-left list inside a full-width container")},
    {TEXT("list.percentage-box"), TEXT("Give the list fixed lengths for percentage flex basis, horizontal "
                                       "flex padding and rounded corners")},
    {TEXT("list.window-axis"), TEXT("Use a vertical block list")},
    {TEXT("list.window-insets"), TEXT("Put padding and spacing inside each row")},
    {TEXT("list.window-policy"),
     TEXT("Use `scroll-start=\"start\"`, or `\"end\"` on iOS or in standalone macOS and Android apps, and "
          "omit "
          "`scroll-restoration`, `keep-mounted` and `estimated-item-width`. `scrollFollowEnd` controls later "
          "updates separately.")},
    {TEXT("list.edge-without-window"), TEXT("Attach reachend to a virtualized list")},
    {TEXT("list.estimate"), TEXT("Give the row estimate a positive literal height")},
    {TEXT("list.estimate-precision"),
     TEXT("Give the estimate in 1/64-point steps within the signed layout range")},
    {TEXT("list.initial-count"), TEXT("Use a literal initial row count from 1 through 64")},
    {TEXT("list.reach-margin"), TEXT("Use one or two nonnegative px or percent lengths")},
    {TEXT("list.follow-end"),
     TEXT("Use a boolean expression on AppKit or a literal boolean on any virtualized list")},
    {TEXT("value.prop.virtualized"), TEXT("Set virtualized to a literal boolean on a list")},
    {TEXT("value.prop.initialItemCount"), TEXT("Set initialItemCount on a virtualized list")},
    {TEXT("value.prop.reachMargin"), TEXT("Set reachMargin on a virtualized list")},
};

struct slice_slice_pair_list lists_repairs(void) {
    return LIST_AT(struct slice_slice_pair_list, REPAIR_TABLE);
}
