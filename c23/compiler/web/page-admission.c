// web/src/page_scroll.rs, LLP 1172.011.001
#include "page-admission.h"
#include "page-scroll.h"
#include "publish.h"
#include "route-modal.h"
#include "route-requests.h"
#include "route-split.h"
#include "drawing.h"
#include "styles-ground.h"
#include "viewport-pointer.h"

#define CSS(name) GENERATED_STYLE_ID_##name

struct box {
    const struct web_projection *context;
    uint32_t site;
};

static struct bindings_row_option first(const struct plan *plan, uint32_t site, enum binding_kind kind,
                                        uint16_t id) {
    const struct nodes_row *node = &plan->nodes.at[site];
    for (uint32_t i = 0; i < node->bindings.len; i++) {
        struct bindings_row b = plan_binding(plan, node->bindings.start + i);
        if (b.kind == kind && b.id == id)
            return (struct bindings_row_option){true, b};
    }
    return (struct bindings_row_option){};
}

static struct bindings_row_option style(struct box box, enum generated_style_id id) {
    return first(box.context->plan, box.site, BINDING_KIND_STYLE, id);
}

static bool matches(struct box box, enum generated_style_id id, const char *const *words, uint32_t count) {
    struct bindings_row_option b = style(box, id);
    if (!b.some)
        return true;
    if (web_pointer_style(box.context, box.site, id, false))
        return false;
    struct slice_option v = bindings_row_direct_text(b.value, box.context->plan);
    return v.some && slice_any(v.value, words, count);
}

#define word(box, id, ...) matches(box, id, (const char *const[]){__VA_ARGS__}, \
                                   sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))

static bool zero(struct box box, enum generated_style_id id) {
    struct bindings_row_option b = style(box, id);
    if (!b.some || web_pointer_style(box.context, box.site, id, false))
        return false;
    struct plan_value_option v = computed_scalar_value(box.context->plan, b.value.expr);
    if (!v.some)
        return false;
    if (v.value.kind == PLAN_VALUE_NUMBER)
        return v.value.number == 0;
    return slice_in(plan_value_as_str(&v.value).value, "0", "0px");
}

static bool centred(struct box box, enum generated_style_id id) {
    return (id == CSS(MARGIN_LEFT) || id == CSS(MARGIN_RIGHT)) && style(box, id).some && word(box, id, "auto");
}

static bool flows(struct box box) {
    return word(box, CSS(POSITION_TYPE), "static", "relative")
           && !style(box, CSS(TOP)).some && !style(box, CSS(RIGHT)).some
           && !style(box, CSS(BOTTOM)).some && !style(box, CSS(LEFT)).some
           && !style(box, CSS(INSET_BLOCK_START)).some && !style(box, CSS(INSET_BLOCK_END)).some
           && !style(box, CSS(INSET_INLINE_START)).some && !style(box, CSS(INSET_INLINE_END)).some;
}

static bool pinned(struct box box) {
    struct bindings_row_option b = style(box, CSS(POSITION_TYPE));
    return b.some && slice_is(bindings_row_direct_text(b.value, box.context->plan).value, "fixed");
}

static bool panel(const struct plan *plan, uint32_t site) {
    return slice_is(sites_literal_text(plan, &plan->nodes.at[site], GENERATED_PROP_ID_ACCESSIBILITY_ROLE).value,
                    "tabpanel");
}

static bool overlay(const struct plan *plan, uint32_t site) {
    return first(plan, site, BINDING_KIND_PROP, GENERATED_PROP_ID_POPOVER).some
           || slice_is(sites_literal_text(plan, &plan->nodes.at[site], GENERATED_PROP_ID_SEMANTIC_TAG).value,
                       "dialog");
}

static bool widens(struct box box, enum generated_style_id id) {
    return style(box, id).some && !zero(box, id) && !centred(box, id);
}

static bool too_wide(struct box box) {
    static const enum generated_style_id widths[] = {CSS(WIDTH), CSS(MIN_WIDTH)};
    struct u32_option parent = sites_enclosing(box.context->plan, box.site);
    bool shrinks = centred(box, CSS(MARGIN_LEFT)) || centred(box, CSS(MARGIN_RIGHT))
                   || !word(box, CSS(ALIGN_SELF), "auto", "stretch")
                   || (parent.some && !word(((struct box){box.context, parent.value}), CSS(ALIGN_ITEMS), "stretch"));
    if (shrinks && word(box, CSS(WIDTH), "auto"))
        return true;
    bool bordered = style(box, CSS(BOX_SIZING)).some && word(box, CSS(BOX_SIZING), "border-box");
    bool around = widens(box, CSS(MARGIN_LEFT)) || widens(box, CSS(MARGIN_RIGHT))
                  || (!bordered && (widens(box, CSS(PADDING_LEFT)) || widens(box, CSS(PADDING_RIGHT))
                                    || widens(box, CSS(BORDER_WIDTH_LEFT)) || widens(box, CSS(BORDER_WIDTH_RIGHT))));
    for (size_t i = 0; i < sizeof widths / sizeof *widths; i++) {
        enum generated_style_id id = widths[i];
        if (!zero(box, id) && (!word(box, id, "auto", "100%") || (around && !word(box, id, "auto"))))
            return true;
    }
    return false;
}

static bool scroll_styles(struct box box) {
    static const enum generated_style_id boxed[] = {
        CSS(SCROLL_SNAP_TYPE), CSS(SCROLL_PADDING_TOP), CSS(SCROLL_PADDING_RIGHT), CSS(SCROLL_PADDING_BOTTOM),
        CSS(SCROLL_PADDING_LEFT), CSS(SCROLL_BEHAVIOR), CSS(SCROLLBAR_WIDTH), CSS(SCROLL_TIMELINE_NAME),
        CSS(OVERSCROLL_BEHAVIOR_X), CSS(OVERSCROLL_BEHAVIOR_Y)
    };
    for (size_t i = 0; i < sizeof boxed / sizeof *boxed; i++)
        if (style(box, boxed[i]).some)
            return true;
    return !word(box, CSS(OVERFLOW_X), "visible", "hidden", "clip") || !word(box, CSS(OVERFLOW_Y), "auto", "scroll");
}

// Every other property on an enclosing box has to be a literal zero.
static bool allowed(enum generated_style_id id) {
    switch (id) {
    case CSS(WIDTH):
    case CSS(HEIGHT):
    case CSS(MAX_HEIGHT):
    case CSS(DISPLAY):
    case CSS(FLEX_DIRECTION):
    case CSS(OVERFLOW_X):
    case CSS(OVERFLOW_Y):
    case CSS(POSITION_TYPE):
    case CSS(TOP):
    case CSS(RIGHT):
    case CSS(BOTTOM):
    case CSS(LEFT):
    case CSS(MAX_WIDTH):
    case CSS(MIN_HEIGHT):
    case CSS(FLEX_GROW):
    case CSS(FLEX_SHRINK):
    case CSS(FLEX_BASIS):
    case CSS(BOX_SIZING):
    case CSS(PADDING_LEFT):
    case CSS(PADDING_RIGHT):
    case CSS(ROW_GAP):
    case CSS(COLUMN_GAP):
    case CSS(JUSTIFY_CONTENT):
    case CSS(ALIGN_ITEMS):
    case CSS(ALIGN_SELF):
    case CSS(DIRECTION):
    case CSS(Z_INDEX):
    case CSS(POINTER_EVENTS):
    case CSS(BACKGROUND_COLOR):
    case CSS(BACKGROUND_IMAGE):
    case CSS(TEXT_COLOR):
    case CSS(OPACITY):
    case CSS(COLOR_SCHEME):
    case CSS(ACCENT_COLOR):
    case CSS(FONT_FAMILY):
    case CSS(FONT_SIZE):
    case CSS(FONT_STYLE):
    case CSS(FONT_WEIGHT):
    case CSS(LETTER_SPACING):
    case CSS(LINE_HEIGHT):
    case CSS(TEXT_ALIGN):
    case CSS(TRANSITION):
    case CSS(ANIMATION):
    case CSS(MODE):
        return true;
    default:
        return false;
    }
}

static bool bare(struct box box) {
    const struct plan *plan = box.context->plan;
    EACH (b, sites_node_bindings(plan, &plan->nodes.at[box.site])) {
        struct generated_style_id_option id = bindings_row_style_id(*b);
        if (id.some && !allowed(id.value) && !centred(box, id.value) && !zero(box, id.value))
            return false;
    }
    return word(box, CSS(OVERFLOW_X), "visible") && word(box, CSS(OVERFLOW_Y), "visible");
}

static bool percent_value(void *context, struct plan_value value) {
    struct slice_option text = plan_value_as_str(&value);
    bool *found = context;
    *found |= text.some && slice_contains(text.value, TEXT("%"));
    return true;
}

static bool percent_height(struct box box) {
    static const enum generated_style_id heights[] = {CSS(HEIGHT), CSS(MIN_HEIGHT), CSS(MAX_HEIGHT)};
    const struct plan *plan = box.context->plan;
    for (size_t i = 0; i < sizeof heights / sizeof *heights; i++) {
        struct bindings_row_option b = style(box, heights[i]);
        if (!b.some)
            continue;
        EACH (step, bytecode_instructions(plan_code(plan, b.value.expr))) {
            if (step->ok && step->value.op == OPCODE_STR
                && slice_contains(plan_str(plan, (struct str_id){(uint32_t)step->value.args.at[0]}), TEXT("%")))
                return true;
        }
        bool found = false;
        code_binding_closed_values(plan, b.value, percent_value, &found);
        if (found)
            return true;
    }
    return false;
}

// A shared component can put the same node both in the header and under it.
// Follow all uses, and cross a slot fill only when looking for descendants.
static bool within(const struct plan *plan, uint32_t page, struct u32_option parent, struct u32_option arm, bool deep) {
    for (;;) {
        struct u32_option at = sites_enclosing_site(plan, parent, arm);
        if (!at.some)
            break;
        if (at.value == page)
            return true;
        if (!deep)
            return false;
        const struct nodes_row *node = &plan->nodes.at[at.value];
        parent = node->parent;
        arm = node->arm;
    }
    if (!arm.some)
        return false;
    uint32_t root;
    do {
        root = arm.value;
        arm = plan_region(plan, plan_arm(plan, root)->region)->arm;
    } while (arm.some);
    EACH (call, plan->component_uses)
        if (plan->component_defs.at[call->def].arm == root && within(plan, page, call->parent, call->arm, deep))
            return true;
    if (deep) {
        EACH (frame, plan->component_use_frames) {
            if (frame->slot_arm.some && frame->slot_arm.value == root) {
                const struct component_uses_row *call = plan_component_use(plan, frame->use_id);
                return within(plan, page, call->parent, call->arm, true);
            }
        }
    }
    return false;
}

static bool layered(const struct plan *plan) {
    if (!plan->router.some)
        return false;
    uint32_t root = 0;
    for (uint32_t i = 0; i < plan->routes.count; i++) {
        if (plan->routes.at[i].tab) {
            root = i;
            break;
        }
    }
    for (uint32_t i = 0; i < plan->routes.count; i++) {
        const struct routes_row *route = &plan->routes.at[i];
        if (!route->tab && i != root && (route->parent.some || !route->notfound))
            return true;
    }
    return web_route_reached(plan).moves;
}

static bool repeated(const struct plan *plan, struct u32_option arm) {
    while (arm.some) {
        const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
        if (region->kind == REGION_KIND_EACH)
            return true;
        arm = region->arm;
    }
    return false;
}

struct refusal {
    uint32_t site;
    const char *why;
};

#define REFUSE(at, why) return (struct refusal){(at), (why)}

static const char beside[] =
    "a box beside the page's scroller would scroll away: move it into a `header` before the scroller, "
    "or into the scroller, where `position=\"sticky\"` and `bottom=0` pin it";

static struct refusal check_owner(struct box owner, uint32_t child, struct u32_option bar, bool headed) {
    const struct plan *plan = owner.context->plan;
    uint32_t at = owner.site;
    if (plan->nodes.at[at].node_type != GENERATED_NODE_TYPE_VIEW || overlay(plan, at))
        REFUSE(at, "only plain boxes can stand around the page's scroller");
    bool fills = flows(owner) || (word(owner, CSS(POSITION_TYPE), "absolute") && zero(owner, CSS(TOP))
                                  && zero(owner, CSS(RIGHT)) && zero(owner, CSS(BOTTOM)) && zero(owner, CSS(LEFT)));
    bool sized = word(owner, CSS(HEIGHT), "auto", "100%", "100vh", "100dvh")
                 && word(owner, CSS(WIDTH), "auto", "100%") && word(owner, CSS(MAX_HEIGHT), "none");
    if (!fills || !sized)
        REFUSE(at, "a box around the page's scroller fills the window: give it `height=\"100%\"`, "
                   "`flex=1 min-height=0`, or `position=\"absolute\" inset=0`");
    if ((!style(owner, CSS(FLEX_DIRECTION)).some && !word(owner, CSS(DISPLAY), "block"))
        || !word(owner, CSS(FLEX_DIRECTION), "column"))
        REFUSE(at, "a box around the page's scroller stacks its header and the page: write `column`");
    if (!bare(owner))
        REFUSE(at, "a box around the page's scroller has only width, colour, text style, inline padding "
                   "and `auto` margins, and no block padding, border, overflow or transform: "
                   "move the other styles into the scroller");
    struct u32_option arm = plan->nodes.at[child].arm;
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        if (i == child || (bar.some && i == bar.value))
            continue;
        const struct nodes_row *sibling = &plan->nodes.at[i];
        struct u32_option parent = sites_enclosing_row(plan, sibling);
        if (!parent.some || parent.value != at)
            continue;
        if (pinned((struct box){owner.context, i})) {
            if (headed && slice_is(sites_literal_text(plan, sibling, GENERATED_PROP_ID_SEMANTIC_TAG).value, "header"))
                REFUSE(i, "one rule keeps the headers of all pages at the top: write `position=\"fixed\"` "
                          "on the `header` of each page, or on none");
            continue;
        }
        if (web_page_exclusive(plan, arm, sibling->arm) || (web_split_pane(plan, i) && web_split_pane(plan, child))
            || (panel(plan, i) && panel(plan, child)) || overlay(plan, i) || sibling->node_type == GENERATED_NODE_TYPE_HEAD)
            continue;
        REFUSE(i, beside);
    }
    EACH (call, plan->component_uses) {
        struct u32_option parent = sites_enclosing_site(plan, call->parent, call->arm);
        if (parent.some && parent.value == at && !web_page_exclusive(plan, arm, call->arm))
            REFUSE(at, beside);
    }
    return (struct refusal){};
}

static struct refusal check_page(struct box page, bool headed) {
    const struct web_projection *context = page.context;
    const struct plan *plan = context->plan;
    uint32_t site = page.site;
    const struct nodes_row *node = &plan->nodes.at[site];
    if (node->node_type != GENERATED_NODE_TYPE_SCROLL_VIEW)
        REFUSE(site, "only a `scroll` can be the page's own scroll");
    if (scroll_styles(page))
        REFUSE(site, "the window scrolls the page, up and down: leave out the styles of a box that scrolls, "
                     "such as `overflow-x`, `overflow-y=\"hidden\"`, `scroll-padding` and `scrollbar-width`, "
                     "or put a `scroll` with them inside the page");
    struct bindings_row_option kept = first(plan, site, BINDING_KIND_PROP, GENERATED_PROP_ID_SCROLL_RESTORATION);
    if (kept.some && !slice_is(bindings_row_direct_text(kept.value, plan).value, "auto"))
        REFUSE(site, "the window's place belongs to the browser's history: leave out `scroll-restoration`, "
                     "or write `document=false`");
    if (style(page, CSS(ORDER)).some || style(page, CSS(ASPECT_RATIO)).some || style(page, CSS(CONTENT_VISIBILITY)).some)
        REFUSE(site, "the page is as tall as its content and stands below its header: put `order`, "
                     "`aspect-ratio` and `content-visibility` on a box inside it");
    if (!flows(page) || web_split_pane(plan, site) || panel(plan, site))
        REFUSE(site, "a position, `navigationKey` and `role=\"tabpanel\"` belong on a box around the page's "
                     "scroller: give the scroller `flex=1 min-height=0` inside it");
    if (too_wide(page))
        REFUSE(site, "the page could be wider than the window: write `max-width` for a narrower page, and "
                     "`width=\"100%\"` for one that is centred or aligned, with `box-sizing=\"border-box\"` "
                     "and no side margins but `auto`");
    if (sites_handles(plan, node, EVENT_KIND_REFRESH))
        REFUSE(site, "the browser owns the pull at the top of a page, so the box reports no `refresh`: "
                     "write `document=false` to keep the box");
    if (web_split_selected(plan) || web_sheet_selector(context).length)
        REFUSE(site, "a `modal` route, `navigationSplit` or `navigationDetent` can show two visits at once. "
                     "The window can scroll only one. Write `document=false` to scroll each box");
    struct u32_option bar = web_page_header(plan, site);
    if (bar.some && style((struct box){context, bar.value}, CSS(ORDER)).some)
        REFUSE(bar.value, "the page's header stands above the page: leave out `order`");
    bool pane = false, tab = false;
    uint32_t child = site;
    for (struct u32_option parent = sites_enclosing(plan, site); parent.some; parent = sites_enclosing(plan, child)) {
        struct refusal check = check_owner((struct box){context, parent.value}, child, bar, headed);
        if (check.why)
            return check;
        child = parent.value;
        pane |= web_split_pane(plan, child);
        tab |= panel(plan, child);
    }
    if (!tab && repeated(plan, node->arm) && layered(plan)
        && !(pane && web_joined_routes(context, web_has_visit(plan))))
        REFUSE(site, "the web build cannot tell when another page covers this one: write the pages in "
                     "`for e in stack(nav)`, each in a box with a `navigationKey`, inside a box with `navigate=`");
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        struct box inner = {context, i};
        const struct nodes_row *item = &plan->nodes.at[i];
        if (percent_height(inner) && within(plan, site, item->parent, item->arm, false))
            REFUSE(i, "the page is as tall as its content, so a height in percent has nothing to measure: "
                      "use `100dvh` or no height");
        if (bar.some && !pinned(inner) && !word(inner, CSS(POSITION_TYPE), "static", "relative", "absolute")
            && (style(inner, CSS(TOP)).some || style(inner, CSS(INSET_BLOCK_START)).some)
            && within(plan, site, item->parent, item->arm, true))
            REFUSE(i, "a box that sticks to the top would hide under the page's `header`: put it in the header");
    }
    return (struct refusal){};
}

static bool scrolls_window(const struct plan *plan) {
    EACH (action, plan->actions)
        EACH (step, bytecode_instructions(plan_code(plan, action->body)))
            if (step->ok && step->value.op == OPCODE_COMMAND && step->value.args.at[1] == 2
                && slice_is(plan_str(plan, (struct str_id){(uint32_t)step->value.args.at[0]}), "scrollBy"))
                return true;
    return false;
}

static bool placed(const struct plan *plan, uint32_t i) {
    if (!first(plan, i, BINDING_KIND_PROP, GENERATED_PROP_ID_SCROLL_TOP).some
        && !first(plan, i, BINDING_KIND_PROP, GENERATED_PROP_ID_SCROLL_LEFT).some)
        return false;
    const struct nodes_row *node = &plan->nodes.at[i];
    return web_arm_shown(plan, node->arm)
           && (!node->parent.some || web_arm_shown(plan, plan->nodes.at[node->parent.value].arm));
}

static void report(const struct web_projection *context, uint32_t site, struct slice message,
                   struct slice_set *seen, struct builder *errors) {
    struct slice actual = site == UINT32_MAX ? TEXT("plan:script") : format("node:{}", site);
    if (!slice_set_add(seen, format("{} {}", actual, message)))
        return;
    if (errors->length)
        put_byte(errors, '\n');
    put_format(errors, "[web.static-required] {}", message);
    struct json_list *findings = context->recording ? context->recording->findings : nullptr;
    if (!findings)
        return;
    struct json range = site == UINT32_MAX ? json_null() : web_node_range(context, site);
    web_refusal(findings, TEXT("web.static-required"), TEXT("finding"), message,
                TEXT("Remove the named requirement or add its web lowering"), range, false);
    struct json *item = &findings->at[findings->count - 1];
    json_set(item, TEXT("actual"), json_text(actual));
    json_set(item, TEXT("host_fact"), json_null());
}

// web/src/scroll_clip.rs, LLP 1172.002 E7
double web_scroll_clip_margin(const struct plan *plan, uint32_t site) {
    struct bindings_row_option b = first(plan, site, BINDING_KIND_PROP, GENERATED_PROP_ID_SCROLL_CLIP_MARGIN);
    if (!b.some)
        return 0;
    struct plan_value_option v = code_binding_literal_value(plan, b.value);
    return v.some && v.value.kind == PLAN_VALUE_NUMBER && v.value.number > 0 ? v.value.number : 0;
}

static struct slice clip_length(struct box box, enum generated_style_id id) {
    struct bindings_row_option b = style(box, id);
    if (!b.some)
        return TEXT("0px");
    if (web_pointer_style(box.context, box.site, id, false))
        return (struct slice){};
    struct plan_value_option value = code_binding_literal_value(box.context->plan, b.value);
    if (!value.some)
        return (struct slice){};
    if (value.value.kind == PLAN_VALUE_NUMBER)
        return format("{}px", value.value.number);
    struct slice text = slice_trim(plan_value_as_str(&value.value).value);
    size_t n = text.length;
    while (n && (is_ascii_lower(text.at[n - 1]) || text.at[n - 1] == '%'))
        n--;
    double number;
    if (!n || !slice_f64(slice_range(text, 0, n), &number))
        return (struct slice){};
    if (n == text.length)
        return format("{}px", text);
    struct slice unit = slice_from(text, n);
    if (slice_in(unit, "px", "em", "rem"))
        return text;
    // Percentages on the sticky box resolve against a different width.
    if (slice_is(unit, "%") && id != CSS(PADDING_LEFT) && id != CSS(PADDING_RIGHT) && id != CSS(COLUMN_GAP))
        return text;
    return (struct slice){};
}

static struct refusal clip_rule(struct box box, double margin, struct builder *css) {
    const struct plan *plan = box.context->plan;
    uint32_t site = box.site;
    if (!style(box, CSS(OVERFLOW_X)).some || !word(box, CSS(OVERFLOW_X), "auto", "scroll"))
        REFUSE(site, "a browser widens the clip of a sideways `scroll` only. Remove it, and leave room "
                     "for the shadow inside this `scroll` with `padding-left` and `padding-right`");
    if (!style(box, CSS(DISPLAY)).some || !word(box, CSS(DISPLAY), "flex")
        || !word(box, CSS(FLEX_DIRECTION), "row") || !word(box, CSS(FLEX_WRAP), "nowrap")
        || !word(box, CSS(JUSTIFY_CONTENT), "normal", "start", "flex-start", "center", "end", "flex-end"))
        REFUSE(site, "the cards have to be the `scroll`'s own children for a drag between two of them to move it. "
                     "Write `scroll display=\"flex\" flex-direction=\"row\"` with the `gap` on it and no `row` inside, "
                     "or remove `-exact-scroll-clip-margin` and leave room for the shadow with `padding-top` and `padding-bottom`");
    if (!style(box, CSS(SCROLLBAR_WIDTH)).some || !word(box, CSS(SCROLLBAR_WIDTH), "none"))
        REFUSE(site, "a scrollbar would stand in the space below the cards, where the mouse cannot take hold of it. "
                     "Write `scrollbar-width=\"none\"` on the `scroll`");
    static const enum generated_style_id paint[] = {
        CSS(BORDER_WIDTH_TOP), CSS(BORDER_WIDTH_RIGHT), CSS(BORDER_WIDTH_BOTTOM), CSS(BORDER_WIDTH_LEFT),
        CSS(BORDER_STYLE_TOP), CSS(BORDER_STYLE_RIGHT), CSS(BORDER_STYLE_BOTTOM), CSS(BORDER_STYLE_LEFT),
        CSS(BACKGROUND_COLOR), CSS(BACKGROUND_IMAGE), CSS(BOX_SHADOW), CSS(OUTLINE_WIDTH), CSS(OUTLINE_STYLE),
        CSS(BACKDROP_FILTER), CSS(CLIP_PATH), CSS(MASK_IMAGE), CSS(POINTER_EVENTS)
    };
    bool bare_box = word(box, CSS(BOX_SIZING), "content-box");
    for (size_t i = 0; i < sizeof paint / sizeof *paint; i++)
        bare_box &= !style(box, paint[i]).some;
    if (!bare_box)
        REFUSE(site, "the `scroll`'s own box grows by the margin in a browser. Put its background, border, shadow, "
                     "mask, `box-sizing` and `pointer-events` on a box around it");
    struct slice top = clip_length(box, CSS(PADDING_TOP)), bottom = clip_length(box, CSS(PADDING_BOTTOM));
    struct slice left = clip_length(box, CSS(PADDING_LEFT)), right = clip_length(box, CSS(PADDING_RIGHT));
    struct slice above = clip_length(box, CSS(MARGIN_TOP)), below = clip_length(box, CSS(MARGIN_BOTTOM));
    struct slice gap = clip_length(box, CSS(COLUMN_GAP));
    if (!top.length || !bottom.length || !left.length || !right.length || !above.length || !below.length
        || !gap.length || style(box, CSS(PADDING_INLINE_START)).some || style(box, CSS(PADDING_INLINE_END)).some)
        REFUSE(site, "the page's rule adds the margin to the `scroll`'s own padding, margin and gap. Write each as "
                     "a literal length such as 12 or \"1rem\", with `padding-left` and `padding-right` for the sides");
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        struct u32_option parent = sites_enclosing(plan, i);
        if (parent.some && parent.value == site
            && !word(((struct box){box.context, i}), CSS(POSITION_TYPE), "static", "relative", "sticky"))
            REFUSE(i, "a browser places this box from the widened edge. Put it in a box of its own inside the "
                      "`scroll`, with `position=\"relative\"`");
    }
    // Give the extra padding back to the layout. A sticky box fills the gaps
    // between cards so that a drag there still moves the shelf.
    if (!css->length)
        put(css, TEXT("[data-exact-scroll-clip]{pointer-events:none}:where([data-exact-scroll-clip]>*)"
                      "{pointer-events:auto}[data-exact-scroll-clip]::before{content:\"\";position:sticky;"
                      "flex:none;align-self:stretch;pointer-events:auto}"));
    put_format(css, "[data-exact-scroll-clip=\"{}\"]{{padding-block:calc({} + {}px) calc({} + {}px)!important;",
               site, top, margin, bottom, margin);
    put_format(css, "margin-block:calc({} - {}px) calc({} - {}px)!important}}", above, margin, below, margin);
    put_format(css, "[data-exact-scroll-clip=\"{}\"]::before{{width:calc(100% + {} + {});", site, left, right);
    put_format(css, "margin-inline:calc(-1*({} + {})) calc(-100% - {});left:calc(-1*{});right:calc(-1*{})}}",
               left, right, gap, left, right);
    return (struct refusal){};
}

bool web_page_admit(const struct web_projection *context, struct slice *styles, struct slice *error) {
    const struct plan *plan = context->plan;
    bool standalone = !context->recording || (!context->recording->embed && !context->recording->has_fragment);
    struct builder errors = {};
    struct slice_set seen = {};
    if (core_plan_binds_property(plan, GENERATED_PROP_ID_SCROLL_CLIP_MARGIN)) {
        struct builder css = {};
        for (uint32_t i = 0; i < plan->nodes.count; i++) {
            double margin = web_scroll_clip_margin(plan, i);
            if (!margin)
                continue;
            struct refusal issue = clip_rule((struct box){context, i}, margin, &css);
            if (issue.why)
                report(context, issue.site, format("-exact-scroll-clip-margin: {}", slice_of(issue.why)), &seen, &errors);
        }
        if (css.length)
            *styles = format("{}{}", *styles, built(&css));
    }
    if (core_plan_binds_property(plan, GENERATED_PROP_ID_SCROLL_RESTORATION)) {
        for (uint32_t i = 0; i < plan->nodes.count; i++) {
            if (!first(plan, i, BINDING_KIND_PROP, GENERATED_PROP_ID_SCROLL_RESTORATION).some)
                continue;
            struct slice_option word = sites_literal_text(plan, &plan->nodes.at[i], GENERATED_PROP_ID_SCROLL_RESTORATION);
            if (!word.some || !slice_in(word.value, "auto", "manual"))
                report(context, i, TEXT("scroll-restoration is \"auto\" (Back and Forward put the box where it was) "
                                        "or \"manual\" (the app places it)"), &seen, &errors);
        }
    }
    if (!standalone && scrolls_window(plan))
        report(context, UINT32_MAX,
               TEXT("scrollBy(x, y): the window belongs to the page that embeds this app: "
                    "name a scroller of the app, `scrollBy(\"id\", x, y)`"), &seen, &errors);
    if (core_plan_binds_property(plan, GENERATED_PROP_ID_SCROLL_DOCUMENT)) {
        bool offset = false, headed = false;
        for (uint32_t i = 0; i < plan->nodes.count; i++) {
            if (web_page_scroller(plan, i)) {
                offset |= context->snapshot && placed(plan, i);
                headed |= web_page_header(plan, i).some;
            }
        }
        for (uint32_t i = 0; i < plan->nodes.count; i++) {
            struct bindings_row_option b = first(plan, i, BINDING_KIND_PROP, GENERATED_PROP_ID_SCROLL_DOCUMENT);
            if (!b.some)
                continue;
            struct plan_value_option v = computed_scalar_value(plan, b.value.expr);
            if (v.some && v.value.kind == PLAN_VALUE_BOOL && !v.value.bool_)
                continue;
            struct refusal issue = {.site = i};
            if (!v.some)
                issue.why = "`document` is written `true` or `false`: a page cannot move its scroll between a box and the window";
            else if (offset)
                issue.why = "a page from `web.url_states` has no session that could place it: leave out `scrollTop` and `scrollLeft`";
            else if (!standalone)
                issue.why = "the document belongs to the page that embeds this app, so its scroller stays a box: write `document=false`";
            else
                issue = check_page((struct box){context, i}, headed);
            if (issue.why)
                report(context, issue.site, format("scroll document: {}", slice_of(issue.why)), &seen, &errors);
        }
    }
    if (!errors.length)
        return true;
    *error = built(&errors);
    return false;
}
