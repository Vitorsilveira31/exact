// web/src/list_window.rs and list_window_lazy.rs (LLP 1250.003 D3)
#include "list-window.h"
#include "projection.h"
#include "emit-expr.h"
#include "host-sources.h"
#include "routes.h"

static const struct bindings_row *prop(const struct plan *plan, const struct nodes_row *node,
                                       enum generated_prop_id key) {
    EACH (binding, sites_node_bindings(plan, node))
        if (bindings_row_is_prop(*binding, key))
            return binding;
    return nullptr;
}

static const struct bindings_row *style(const struct plan *plan, const struct nodes_row *node,
                                        enum generated_style_id key) {
    EACH (binding, sites_node_bindings(plan, node))
        if (bindings_row_is_style(*binding, key))
            return binding;
    return nullptr;
}

static struct slice word(const struct plan *plan, const struct bindings_row *binding) {
    if (!binding)
        return (struct slice){};
    struct slice_option text = bindings_row_direct_text(*binding, plan);
    return text.some ? slice_trim_of(text.value, TEXT(" \t\n\r")) : (struct slice){};
}

static bool flag(const struct plan *plan, const struct bindings_row *binding) {
    if (!binding)
        return false;
    struct u8_list code = plan_code(plan, binding->expr);
    return code.count == 3 && code.at[0] == OPCODE_BOOL && code.at[1] == 1 && code.at[2] == OPCODE_RETURN;
}

static double section_metric(struct slice text) {
    struct sheet_metric_option metric = metrics_sheet(text);
    if (!metric.some)
        return NAN;
    struct metric_value value = sheet_metric_value(&metric.value, METRICS_COLUMN_NEUTRAL);
    return value.kind == METRIC_VALUE_NUMBER ? value.number : NAN;
}

static bool section_bottom(void *raw, struct plan_value value) {
    double n = value.kind == PLAN_VALUE_NUMBER ? value.number
               : value.kind == PLAN_VALUE_STR  ? section_metric(value.str)
                                               : NAN;
    if (!(n >= 0))
        return false;
    double *bare = raw;
    *bare = fmax(*bare, n);
    return true;
}

static double pixels(const struct plan *plan, const struct bindings_row *binding) {
    if (!binding)
        return NAN;
    struct u8_list code = plan_code(plan, binding->expr);
    if (code.count == 10 && code.at[0] == OPCODE_NUMBER && code.at[9] == OPCODE_RETURN) {
        EACH (op, bytecode_instructions(code))
            if (op->ok && op->value.op == OPCODE_NUMBER)
                return op->value.number;
    }
    struct slice text = word(plan, binding);
    if (!binding->written && slice_starts(text, TEXT("-exact-grouped-")))
        return section_metric(text);
    if (!slice_ends(text, TEXT("px")))
        return NAN;
    text.length -= 2;
    double n;
    return slice_f64(text, &n) && isfinite(n) ? n : NAN;
}

static bool in_flow(const struct plan *plan, const struct nodes_row *node) {
    const struct bindings_row *position = style(plan, node, GENERATED_STYLE_ID_POSITION_TYPE);
    return (!position || slice_in(word(plan, position), "static", "relative"))
           && !style(plan, node, GENERATED_STYLE_ID_TOP) && !style(plan, node, GENERATED_STYLE_ID_RIGHT)
           && !style(plan, node, GENERATED_STYLE_ID_BOTTOM) && !style(plan, node, GENERATED_STYLE_ID_LEFT)
           && !style(plan, node, GENERATED_STYLE_ID_TRANSFORM);
}

static bool bounded(const struct plan *plan, const struct bindings_row *binding) {
    return binding
           && !slice_in(word(plan, binding), "none", "auto", "min-content", "max-content", "fit-content");
}

static bool in_row(const struct plan *plan, uint32_t root, struct u32_option arm) {
    while (arm.some) {
        if (arm.value == root)
            return true;
        arm = plan_region(plan, plan_arm(plan, arm.value)->region)->arm;
    }
    return false;
}

// Private slots and timers are mounted during paint, in row order. They must keep
// their keyed owners even when a row scrolls outside the visible band.
static bool owns_state(const struct plan *plan, uint32_t arm) {
    if (u32_set_has(plan_timed_arms(plan), arm))
        return true;
    EACH (slot, plan->slots)
        if (in_row(plan, arm, slot->owner))
            return true;
    EACH (use, plan->component_uses) {
        if (!in_row(plan, arm, use->arm))
            continue;
        uint32_t body = plan_component_def(plan, use->def)->arm;
        EACH (slot, plan->slots)
            if (in_row(plan, body, slot->owner))
                return true;
    }
    return false;
}

static bool can_recycle(const struct plan *plan, uint32_t arm) {
    EACH (use, plan->component_uses)
        if (in_row(plan, arm, use->arm))
            return false;
    EACH (node, plan->nodes) {
        if (!in_row(plan, arm, node->arm))
            continue;
        if (node->node_type != GENERATED_NODE_TYPE_VIEW && node->node_type != GENERATED_NODE_TYPE_TEXT
            && node->node_type != GENERATED_NODE_TYPE_PRESSABLE
            && node->node_type != GENERATED_NODE_TYPE_IMAGE)
            return false;
        if (node->handlers.len > 1
            || (node->handlers.len && plan_handler(plan, node->handlers.start)->event != EVENT_KIND_PRESS)
            || node->surface.some || prop(plan, node, GENERATED_PROP_ID_AUTOFOCUS)
            || prop(plan, node, GENERATED_PROP_ID_MODE))
            return false;
    }
    return true;
}

static bool has_fragments(const struct plan *plan, uint32_t root) {
    EACH (node, plan->nodes)
        if (in_row(plan, root, node->arm) && prop(plan, node, GENERATED_PROP_ID_ID))
            return true;
    return false;
}

// A prefix of a paginated resource retains its keys only if they are computed
// from the item and its position, independent of surrounding state.
static struct slice page_view(const struct plan *plan, const struct regions_row *region) {
    if (!plan->resource_pages.count)
        return (struct slice){};
    EACH (op, bytecode_input_instructions(plan, plan_code(plan, region->key))) {
        if (!op->ok)
            return (struct slice){};
        switch (op->value.op) {
        case OPCODE_LOAD_ITEM:
        case OPCODE_LOAD_INDEX:
            if (op->value.args.at[0])
                return (struct slice){};
            break;
        case OPCODE_LOAD_SLOT:
        case OPCODE_LOAD_RESOURCE:
        case OPCODE_LOAD_BOUND:
        case OPCODE_LOAD_DERIVE:
            return (struct slice){};
        default:
            break;
        }
    }
    struct u8_list code = plan_code(plan, region->subject);
    struct u32_option resource = bytecode_direct(code, OPCODE_LOAD_RESOURCE);
    if (resource.some && plan_pagination(plan, resource.value))
        return format("pageView(resources[{}],-1)", resource.value);
    struct u32_option derive = bytecode_direct(code, OPCODE_LOAD_DERIVE);
    struct page_projection_option flat =
        derive.some ? bytecode_page_derive(plan, derive.value) : bytecode_page_projection(plan, code);
    return flat.some ? format("pageView(resources[{}],{})", flat.value.resource, flat.value.field)
                     : (struct slice){};
}

static struct web_window window_at(const struct plan *plan, uint32_t site) {
    const struct nodes_row *list = &plan->nodes.at[site];
    if (list->node_type != GENERATED_NODE_TYPE_LIST
        || !flag(plan, prop(plan, list, GENERATED_PROP_ID_VIRTUALIZED)))
        return (struct web_window){};
    const struct bindings_row *display = style(plan, list, GENERATED_STYLE_ID_DISPLAY);
    const struct bindings_row *overflow = style(plan, list, GENERATED_STYLE_ID_OVERFLOW_Y);
    if ((display && !slice_is(word(plan, display), "block")) || !in_flow(plan, list)
        || (overflow && !slice_in(word(plan, overflow), "auto", "scroll"))
        || style(plan, list, GENERATED_STYLE_ID_ROW_GAP)
        || style(plan, list, GENERATED_STYLE_ID_SCROLL_SNAP_TYPE))
        return (struct web_window){};
    const struct regions_row *region = nullptr;
    EACH (child, plan->regions) {
        if (!child->parent.some || child->parent.value != site)
            continue;
        if (region || child->kind != REGION_KIND_EACH || !child->key.len || child->arms.len != 1)
            return (struct web_window){};
        region = child;
    }
    if (!region)
        return (struct web_window){};
    uint32_t arm = region->arms.start;
    const struct nodes_row *row = nullptr;
    EACH (child, plan->nodes) {
        if (child->parent.some && child->parent.value == site)
            return (struct web_window){};
        if (!child->parent.some && child->arm.some && child->arm.value == arm) {
            if (row)
                return (struct web_window){};
            row = child;
        }
    }
    EACH (child, plan->regions)
        if (!child->parent.some && child->arm.some && child->arm.value == arm)
            return (struct web_window){};
    EACH (child, plan->component_uses)
        if (!child->parent.some && child->arm.some && child->arm.value == arm)
            return (struct web_window){};
    EACH (child, plan->component_slots)
        if (!child->parent.some && child->arm.some && child->arm.value == arm)
            return (struct web_window){};
    if (!row || !in_flow(plan, row) || owns_state(plan, arm))
        return (struct web_window){};
    bool passive = row->node_type == GENERATED_NODE_TYPE_VIEW || row->node_type == GENERATED_NODE_TYPE_TEXT
                   || row->node_type == GENERATED_NODE_TYPE_IMAGE;
    if (!passive && row->node_type != GENERATED_NODE_TYPE_PRESSABLE)
        return (struct web_window){};
    const struct bindings_row *mode = style(plan, row, GENERATED_STYLE_ID_DISPLAY);
    const struct bindings_row *height = style(plan, row, GENERATED_STYLE_ID_HEIGHT);
    const struct bindings_row *maximum = style(plan, row, GENERATED_STYLE_ID_MAX_HEIGHT);
    const struct bindings_row *minimum = style(plan, row, GENERATED_STYLE_ID_MIN_HEIGHT);
    const struct bindings_row *above = style(plan, row, GENERATED_STYLE_ID_MARGIN_TOP);
    const struct bindings_row *below = style(plan, row, GENERATED_STYLE_ID_MARGIN_BOTTOM);
    bool sections = slice_in(word(plan, prop(plan, list, GENERATED_PROP_ID_LIST_STYLE)), "plain", "grouped",
                             "inset-grouped");
    double top = pixels(plan, above), bottom = pixels(plan, below), bare = 0;
    bool gap =
        sections && below && isnan(bottom) && code_binding_closed_values(plan, *below, section_bottom, &bare);
    if (sections && (!(top >= 0) || (!gap && !(bottom >= 0))))
        return (struct web_window){};
    if ((mode && !slice_in(word(plan, mode), "block", "flex", "grid"))
        || (maximum
            && (isnan(pixels(plan, maximum))
                || (row->node_type != GENERATED_NODE_TYPE_IMAGE
                    && !slice_in(word(plan, style(plan, row, GENERATED_STYLE_ID_OVERFLOW_Y)), "hidden",
                                 "clip", "auto", "scroll"))))
        || (minimum && isnan(pixels(plan, minimum))) || (above && !(top >= 0))
        || (below && !gap && !(bottom >= 0)) || slice_ends(word(plan, height), TEXT("%")))
        return (struct web_window){};
    const struct bindings_row *port = style(plan, list, GENERATED_STYLE_ID_HEIGHT);
    const struct bindings_row *limit = style(plan, list, GENERATED_STYLE_ID_MAX_HEIGHT);
    const struct bindings_row *grow = style(plan, list, GENERATED_STYLE_ID_FLEX_GROW);
    const struct bindings_row *min = style(plan, list, GENERATED_STYLE_ID_MIN_HEIGHT);
    bool flex = pixels(plan, grow) > 0 && pixels(plan, min) == 0;
    bool document = !bounded(plan, port) && !bounded(plan, limit) && !flex;
    if (document) {
        if (!display || !slice_is(word(plan, limit), "none") || port || min || grow || overflow
            || style(plan, list, GENERATED_STYLE_ID_FLEX_BASIS))
            return (struct web_window){};
        for (struct u32_option parent = list->parent; parent.some;
             parent = plan->nodes.at[parent.value].parent) {
            const struct nodes_row *owner = &plan->nodes.at[parent.value];
            if (owner->node_type == GENERATED_NODE_TYPE_LIST
                || owner->node_type == GENERATED_NODE_TYPE_SCROLL_VIEW || !in_flow(plan, owner)
                || style(plan, owner, GENERATED_STYLE_ID_OVERFLOW_Y)
                || style(plan, owner, GENERATED_STYLE_ID_OVERFLOW_X)
                || bounded(plan, style(plan, owner, GENERATED_STYLE_ID_HEIGHT))
                || bounded(plan, style(plan, owner, GENERATED_STYLE_ID_MAX_HEIGHT))
                || bounded(plan, style(plan, owner, GENERATED_STYLE_ID_FLEX_BASIS)))
                return (struct web_window){};
        }
    }
    double pitch = pixels(plan, height);
    bool measured =
        !(pitch > 0) || maximum || minimum || above || below
        || (!passive && !slice_is(word(plan, style(plan, row, GENERATED_STYLE_ID_APPEARANCE)), "none"))
        || style(plan, row, GENERATED_STYLE_ID_PADDING_TOP)
        || style(plan, row, GENERATED_STYLE_ID_PADDING_BOTTOM)
        || style(plan, row, GENERATED_STYLE_ID_BORDER_WIDTH_TOP)
        || style(plan, row, GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM);
    const struct bindings_row *estimate = prop(plan, list, GENERATED_PROP_ID_ESTIMATED_ITEM_HEIGHT);
    if (measured)
        pitch = pixels(plan, estimate);
    uint32_t hold = slice_is(word(plan, prop(plan, list, GENERATED_PROP_ID_SCROLL_START)), "end");
    if (flag(plan, prop(plan, list, GENERATED_PROP_ID_SCROLL_FOLLOW_END)))
        hold |= 2;
    return (struct web_window){
        .active = true,
        .root = (uint32_t)(row - plan->nodes.at),
        .region = (uint32_t)(region - plan->regions.at),
        .page = page_view(plan, region),
        .document = document,
        .measured = measured,
        .padded = !document && style(plan, list, GENERATED_STYLE_ID_PADDING_TOP),
        .pitch = pitch > 0 ? pitch : 32,
        .height = pixels(plan, port),
        .hold = hold,
        .fragments = has_fragments(plan, arm),
        .keep = prop(plan, list, GENERATED_PROP_ID_KEEP_MOUNTED),
        .estimate = measured && isnan(pitch) ? estimate : nullptr,
        .recycle = can_recycle(plan, arm),
        .sections = sections,
        .section_top = gap ? 0 : top - fmin(top, bottom),
        .section_inset = gap ? top : fmin(top, bottom),
        .section_bare = bare,
        .foot = gap ? below : nullptr,
    };
}

bool web_list_window(const struct plan *plan, uint32_t site) {
    return window_at(plan, site).active;
}

bool web_list_styles_rows(const struct plan *plan, uint32_t site) {
    const struct bindings_row *enabled = prop(plan, &plan->nodes.at[site], GENERATED_PROP_ID_VIRTUALIZED);
    if (!enabled || web_list_window(plan, site))
        return false;
    struct plan_value_option literal = computed_scalar_value(plan, enabled->expr);
    return !literal.some || literal.value.kind != PLAN_VALUE_BOOL || literal.value.bool_;
}

enum generated_prop_id web_list_estimate(const struct plan *plan, uint32_t site) {
    const struct nodes_row *node = &plan->nodes.at[site];
    return prop(plan, node, GENERATED_PROP_ID_ESTIMATED_ITEM_WIDTH)
               ? GENERATED_PROP_ID_ESTIMATED_ITEM_WIDTH
               : GENERATED_PROP_ID_ESTIMATED_ITEM_HEIGHT;
}

bool web_list_windows(const struct plan *plan) {
    for (uint32_t i = 0; i < plan->nodes.count; i++)
        if (web_list_window(plan, i))
            return true;
    return false;
}

struct web_window web_window_region(const struct plan *plan, const struct regions_row *region) {
    if (region->kind == REGION_KIND_EACH && region->parent.some)
        return window_at(plan, region->parent.value);
    return (struct web_window){};
}

uint32_t web_window_begin(struct builder *html, struct web_window window, uint32_t count) {
    if (!window.active || !count)
        return count;
    put(html,
        TEXT("<div data-k=\"window-rail\" style=\"position:relative;overflow-anchor:none;flex:none;height:"));
    put_f64(html, window.pitch * count);
    if (window.sections) {
        put(html, TEXT("px;--exact-section-top:"));
        put_f64(html, window.section_top);
        if (window.foot) {
            put(html, TEXT("px;--exact-section-gap:"));
            put_f64(html, window.section_inset);
        }
    }
    put(html, TEXT("px\">"));
    double port = window.height > 0 ? window.height : 960;
    return (uint32_t)fmin(count, ceil(port / window.pitch) + 1);
}

void web_window_slot(struct builder *html, struct web_window window, uint32_t i, uint32_t count,
                     struct slice marker) {
    if (window.sections) {
        put_format(html, "<div data-section-pos=\"{}\"", i + 1);
        if (window.foot && i + 1 == count)
            put(html, TEXT(" data-section-end=\"\""));
    } else
        put_format(html, "<div role=\"listitem\" aria-posinset=\"{}\" aria-setsize=\"{}\"", i + 1, count);
    web_attribute(html, TEXT("data-window-item"), marker);
    if (window.measured)
        put(html, TEXT(" style=\"display:flow-root\">"));
    else {
        put(html, TEXT(" style=\"position:absolute;inset-inline:0;top:"));
        put_f64(html, window.pitch * i);
        put(html, TEXT("px\">"));
    }
}

void web_window_options(struct builder *out, struct web_window window) {
    put_format(out, "{{root:{},region:{},windowHold:{},windowPitch:", window.root, window.region,
               window.hold);
    put_f64(out, window.pitch);
    if (window.page.length)
        put(out, TEXT(",pages:true"));
    if (window.sections) {
        put(out, TEXT(",sectionTop:"));
        put_f64(out, window.section_top);
        put(out, TEXT(",sectionInset:"));
        put_f64(out, window.section_inset);
        if (window.foot) {
            put(out, TEXT(",sectionGap:"));
            put_f64(out, window.section_inset);
            put(out, TEXT(",sectionBare:"));
            put_f64(out, window.section_bare);
        }
    }
    if (window.document)
        put(out, TEXT(",windowDocument:true"));
    if (window.measured)
        put(out, TEXT(",windowEstimate:true"));
    if (window.padded)
        put(out, TEXT(",windowPadded:true"));
    if (window.fragments)
        put(out, TEXT(",windowFragment:true"));
    if (window.recycle)
        put(out, TEXT(",windowRecycle:true"));
    put(out, TEXT("},"));
}

// A fragment can name a descendant of an unmounted row. Lower just the path to
// each id, including branch conditions and nested loops, without mounting controls.
bool web_window_fragments(struct web_projection *context, struct web_window window, struct builder *out,
                          bool (*depends)(struct web_projection *, struct plan_code, bool),
                          struct slice *error) {
    const struct plan *plan = context->plan;
    uint32_t root = plan->nodes.at[window.root].arm.value;
    const struct web_scope *outer = context->scope;
    put_format(out, ",({},{},$target)=>false", outer->item_js, outer->index_js);
    EACH (node, plan->nodes) {
        if (!in_row(plan, root, node->arm))
            continue;
        const struct bindings_row *id = prop(plan, node, GENERATED_PROP_ID_ID);
        if (!id)
            continue;
        struct u32_list path = {};
        uint32_t arm = node->arm.value;
        while (arm != root) {
            PUSH(&path, arm);
            arm = plan_region(plan, plan_arm(plan, arm)->region)->arm.value;
        }
        put(out, TEXT("||("));
        EACH_BACK (child, path) {
            uint32_t index = plan_arm(plan, *child)->region;
            const struct regions_row *region = plan_region(plan, index);
            struct web_scope *frame = allocate(sizeof *frame);
            frame->caller = context->scope;
            frame->region = (struct u32_option){true, index};
            frame->item_js = format("$item{}", index);
            frame->index_js = format("$index{}", index);
            struct builder subject = {};
            depends(context, region->subject, true);
            if (!web_emit_expr(context, region->subject, &subject, error)) {
                context->scope = outer;
                return false;
            }
            if (region->kind == REGION_KIND_EACH) {
                put_format(out, "({}).some(({}, {})=>", built(&subject), frame->item_js, frame->index_js);
            } else {
                bool first = *child == region->arms.start;
                if (region->kind == REGION_KIND_MATCH) {
                    frame->item_js = format("({})", built(&subject));
                    put_format(out, "({}{}null&&", frame->item_js, first ? TEXT("!==") : TEXT("==="));
                } else {
                    put_format(out, "({}({})&&", first ? TEXT("") : TEXT("!"), built(&subject));
                }
            }
            context->scope = frame;
        }
        depends(context, id->expr, true);
        put(out, TEXT("$target===("));
        bool ok = web_emit_expr(context, id->expr, out, error);
        context->scope = outer;
        if (!ok)
            return false;
        put(out, TEXT("))"));
        for (uint32_t i = 0; i < path.count; i++)
            put_byte(out, ')');
    }
    return true;
}

static void edge_margin(struct builder *out, struct slice text) {
    bool percent = slice_ends(text, TEXT("%"));
    double value;
    if (percent || slice_ends(text, TEXT("px")))
        text.length -= percent ? 1 : 2;
    if (!slice_f64(text, &value) || !isfinite(value) || value < 0) {
        value = 100;
        percent = true;
    }
    put_f64(out, percent ? value / 100 : value);
    if (percent)
        put(out, TEXT("*h"));
}

bool web_window_listener(const struct plan *plan, uint32_t site, enum event_kind event, uint32_t node,
                         struct builder *out) {
    if (event == EVENT_KIND_SCROLL && web_list_window(plan, site)) {
        put_format(out, "windowListen(n{},e=>{{", node);
        return true;
    }
    if (event != EVENT_KIND_REACHSTART && event != EVENT_KIND_REACHEND)
        return false;
    const struct nodes_row *list = &plan->nodes.at[site];
    struct slice margin = word(plan, prop(plan, list, GENERATED_PROP_ID_REACH_MARGIN));
    struct slice first = margin, last = margin;
    if (slice_split_once(margin, TEXT(" "), &first, &last))
        last = slice_trim_of(last, TEXT(" \t\r\n"));
    put_format(out, "listEdge(n{},{},h=>[", node, event == EVENT_KIND_REACHSTART ? 1 : 0);
    edge_margin(out, first);
    put_byte(out, ',');
    edge_margin(out, last);
    put(out, TEXT("],e=>{return "));
    return true;
}

struct web_window_selection {
    bool exits, retire;
    bool element, document, measured, fixed, start, end, scroll, after_scroll, fragments, hold, padded;
    bool recycle, no_recycle, keep, estimate, pages, baked, routes, heights, sections, gaps, images;
};

static bool lazy_rows(struct web_window_selection flags) {
    return flags.exits && !flags.pages && !flags.gaps;
}

static bool branch(struct web_window_selection flags, struct slice key) {
    if (slice_is(key, "lazy"))
        return lazy_rows(flags);
    if (slice_is(key, "intersection"))
        return flags.retire;
    if (slice_in(key, "patch-items", "pins", "pinned", "saves-height"))
        return true;
    if (slice_is(key, "document-port"))
        return flags.document;
    if (slice_is(key, "either-port"))
        return flags.element && flags.document;
    if (slice_is(key, "either-extent"))
        return flags.measured && flags.fixed;
    if (slice_is(key, "proven"))
        return flags.fixed;
    if (slice_is(key, "padded"))
        return flags.padded;
    if (slice_is(key, "window-element"))
        return flags.element;
    if (slice_is(key, "document-kept-port"))
        return flags.measured && flags.document;
    if (slice_is(key, "measured-end"))
        return flags.measured && flags.end;
    if (slice_in(key, "measured", "glides"))
        return flags.measured;
    if (slice_is(key, "scroll-events"))
        return flags.measured || flags.scroll;
    if (slice_is(key, "scroll"))
        return flags.scroll;
    if (slice_is(key, "after-scroll"))
        return flags.after_scroll;
    if (slice_is(key, "holds-end"))
        return flags.hold;
    if (slice_in(key, "fragments", "fragment-children"))
        return flags.fragments;
    if (slice_is(key, "recycle"))
        return flags.recycle;
    if (slice_is(key, "either-recycle"))
        return flags.no_recycle;
    if (slice_is(key, "resize-pitch"))
        return flags.estimate;
    if (slice_in(key, "pages", "indexed"))
        return flags.pages;
    if (slice_is(key, "baked"))
        return flags.baked;
    if (slice_is(key, "sections"))
        return flags.sections;
    if (slice_is(key, "section-gaps"))
        return flags.gaps;
    if (slice_is(key, "window-image"))
        return flags.images;
    if (slice_is(key, "window-kept"))
        return flags.heights;
    if (slice_is(key, "recorded"))
        return flags.routes;
    if (slice_is(key, "either-kept-port"))
        return flags.element && flags.document;
    if (slice_is(key, "keep"))
        return flags.keep;
    if (slice_is(key, "start"))
        return flags.start;
    if (slice_is(key, "end"))
        return flags.end;
    if (slice_is(key, "margin"))
        return flags.start || flags.end;
    if (slice_is(key, "enters"))
        return flags.keep || flags.start || flags.end;
    if (slice_is(key, "leads"))
        return flags.keep || flags.start;
    return false;
}

// Specialize only the runtime templates. Authored strings may contain control markers.
static bool template_part(struct builder *script, struct slice source, struct web_window_selection flags,
                          struct slice *error) {
    struct builder part = {};
    struct builder *out = &part;
    struct frame {
        struct slice key;
        bool parent, choice;
    } stack[32];
    uint32_t depth = 0;
    bool visible = true;
    struct slice left, rest, marker;
    source = slice_replace(source, TEXT("r.addEventListener("), TEXT("document.addEventListener("));
    source = slice_replace(source, TEXT("windowDropTree(r)"), TEXT("windowDropTree(document)"));
    if (flags.retire)
        source = slice_replace(source, TEXT("retireIntersection(node);"), TEXT("$retireNode(node);"));
    if (flags.sections)
        source =
            slice_replace(source, TEXT("state.first=first;"),
                          TEXT("if(state.sectionInset!=null)paint.$groupWindow?.(node);state.first=first;"));
    if (flags.gaps)
        source = slice_replace(
            source, TEXT("w?rows.footed(w.src[i],w.site):children.some(child=>child.tag==='footer')"),
            TEXT("rows.footed?.(w?w.src[i]:children)"));
    if (flags.heights) {
        source = slice_replace(source, TEXT("routeTop()[0]"), TEXT("windowVisitID()"));
        source = slice_replace(source, TEXT("visit,node.dataset.k"), TEXT("visit,windowPath(node)"));
        source = slice_replace(source, TEXT("retryScroll()"), TEXT("windowRetry?.()"));
    }
    while (slice_split_once(source, TEXT("/*"), &left, &rest)) {
        if (visible)
            put(out, left);
        if (!slice_split_once(rest, TEXT("*/"), &marker, &source))
            goto invalid;
        if (slice_is(marker, "}else{")) {
            if (!depth)
                goto invalid;
            visible = stack[depth - 1].parent && !stack[depth - 1].choice;
        } else if (slice_ends(marker, TEXT("{"))) {
            marker.length--;
            if (depth == sizeof stack / sizeof *stack)
                goto invalid;
            bool choice = branch(flags, marker);
            stack[depth++] = (struct frame){marker, visible, choice};
            visible &= choice;
        } else if (slice_starts(marker, TEXT("}"))) {
            if (!depth || !slice_equal(stack[depth - 1].key, slice_from(marker, 1)))
                goto invalid;
            visible = stack[--depth].parent;
        } else if (visible && slice_is(marker, "list.scroll-to")) {
            put(out, TEXT("{if(port===node)node.scrollTo({top:offset+(state.inset??0),behavior:'instant'});"
                          "else window.scrollTo({top:scrollY+rail.getBoundingClientRect().top+offset,"
                          "behavior:'instant'});}"));
        } else if (visible && slice_is(marker, "list.key-budget")) {
            put_format(out, "{}", (size_t)MAX_STRING);
        } else if (visible && slice_is(marker, "list.native-link")) {
            put(out, TEXT("[target]:not([target=\"\"],[target=_self i]),[download]"));
        } else if (visible && slice_is(marker, "list.preview")) {
            if (flags.pages)
                put(out, TEXT("windowMaterialize(row);"));
            put(out, TEXT("if(row.matches)return row.matches(id);"));
        } else if (visible) {
            goto invalid;
        }
    }
    if (depth)
        goto invalid;
    put(out, source);
    EACH (line, slice_split(built(out), TEXT("\n"))) {
        struct slice text = slice_trim_of(*line, TEXT(" \t\r"));
        if (!text.length || slice_starts(text, TEXT("//")))
            continue;
        put(script, text);
        put_byte(script, '\n');
    }
    return true;
invalid:
    *error = TEXT("Unbalanced or unknown web list template branch");
    return false;
}

// Row factories capture listeners once. Only the visible slots need DOM nodes and
// expression evaluations. A retained key keeps its controls when the list moves.
static void row_factories(struct builder *out, struct web_window_selection flags) {
    put(out,
        TEXT("function windowKeyed(options,t,z,build){const node=t.parentElement;let first=true,pageKey;"
             "return(s,items,key,id,extra)=>{const state=windowLists.get(node);"
             "const checked=(x,i)=>{const k=key(x,i);"
             "if(typeof k!=='string'&&typeof k!=='boolean'&&!Number.isFinite(k))throw Error('invalid key');"
             "return k};const make=(x,i,k,name)=>({key:name,k,x,i,s,build,t,node,attrs:{},"));
    if (flags.gaps)
        put(out, TEXT("children:[x,i],"));
    put(out, TEXT("matches:id&&(target=>id(x,i,target)),apply:state?.slots.get(state.keys.get(name))?._plan?."
                  "(s,x,i)});"
                  "let children;"));
    if (flags.pages)
        put(out,
            TEXT("if(options.pages){pageKey||=([x,i])=>checked(x,i);"
                 "children=windowPageRows(items,pageKey,([x,i],name)=>make(x,i,key(x,i),name),"
                 "[''],'n'+options.root,options.region);"
                 "for(const i of state?.slots.keys()||[])if(i<children.length)windowMaterialize(children[i])"
                 "}else "));
    if (lazy_rows(flags)) {
        // Stage retained rows before exits. Unmounted rows are resolved by the slot that adopts them.
        put(out, TEXT("const base='n'+options.root,prefix=base+'r'+options.region+':';"
                      "children=windowEach(items.map((x,i)=>[x,i,checked(x,i)]),entry=>entry[2],"
                      "([x,i,k],raw)=>[make(x,i,k,prefix+raw)],[],base,options.region,false);"
                      "for(const row of children){const i=row._i;"
                      "if(id)row.matches=target=>id(items[i],i,target);"
                      "const slot=state?.slots.get(state.keys.get(row.key));if(slot)windowResolve(slot,row)}"));
    } else {
        put(out, TEXT("{const counts=new Map();children=items.map((x,i)=>{const k=checked(x,i);"
                      "const count=counts.get(k)||0;counts.set(k,count+1);"
                      "const name='n'+options.root+'r'+options.region+':'+JSON.stringify(k)+':'+count;"
                      "return make(x,i,k,name)})}"));
    }
    if (flags.gaps)
        put(out, TEXT("if(extra?.foot)children.footed=([x,i])=>extra.foot(x,i);"));
    if (flags.exits)
        put(out, TEXT("if(state&&(!children._page||children._page!==state.rows?._page"
                      "||children._parent!==state.rows?._parent||children.length<state.rows.length)){"
                      "const keys=new Set();for(const item of children){keys.add(item.key);$exit.keep(node,item.key)}"
                      "for(const slot of state.slots.values()){const key=slot.dataset.k.slice(2);"
                      "if(!keys.has(key))$exit.slot(node,key,slot)}}"));
    put(out, TEXT("return()=>{if(first){t.remove();z.remove();first=false;node._windowKey='n'+options.root;"
                  "if(!node.hasAttribute('role'))node.setAttribute('role','list')}"
                  "windowRows(node,{...options,...extra,children"));
    if (flags.scroll)
        put(out,
            TEXT(",windowScroll:!!node._listScroll});windowLists.get(node).reportScroll=node._listScroll;"));
    else
        put(out, TEXT("});"));
    put(out, TEXT("}}}"
                  "function patch(parent,rows){if(!rows.length){"
                  "for(const child of parent.children)windowDropTree(child);"
                  "parent.replaceChildren();parent._plan=null;return}"
                  "if(!rows[0].windowItem){const row=rows[0];"));
    if (flags.pages)
        put(out, TEXT("windowMaterialize(row);"));
    put(out,
        TEXT("if(!parent._plan){"
             "const "
             "root=row.t.content.cloneNode(true);parent._plan=row.build(root);parent.replaceChildren(root)}"
             "(row.apply||parent._plan(row.s,row.x,row.i))();row.apply=null;"
             "const "
             "element=parent.firstElementChild;element.dataset.k=row.key;element.dataset.exactRowKey=row.key;"
             "if(row.node.hasAttribute('data-exact-reorder'))parent.dataset.rowKey=row.k;return}"
             "const existing=new Map(Array.from(parent.children,n=>[n.dataset.k,n]));"
             "let before=parent.firstElementChild;for(const spec of rows){"
             "const slot=existing.get(spec.key)||document.createElement('div');existing.delete(spec.key);"
             "slot.dataset.k=spec.key;"));
    if (flags.gaps)
        put(out, TEXT("if(!('data-section-end'in spec.attrs))slot.removeAttribute('data-section-end');"));
    put(out, TEXT("for(const [key,v]of Object.entries(spec.attrs))"
                  "if(slot.getAttribute(key)!==String(v))slot.setAttribute(key,v);"
                  "windowPatchItem(slot,spec.windowItem);if(slot!==before)parent.insertBefore(slot,before);"
                  "before=slot.nextElementSibling}"
                  "for(const child of existing.values()){windowDropTree(child);child.remove()}}"));
}

// Each pool belongs to a single row factory. Its template shape and listener
// wiring are invariant, so reuse needs only fresh captures and slot attributes.
static void recycling(struct builder *out, struct web_window_selection flags) {
    if (!lazy_rows(flags))
        put(out, TEXT("function windowClearStub(row){if(row)row.apply=null}"));
    put(out, TEXT("function windowTakePool(pool,state,i){const slot=pool.pop(),spec=windowSlot(state,i);"
                  "slot.dataset.k=spec.key;for(const [key,v]of Object.entries(spec.attrs))"
                  "if(slot.getAttribute(key)!==String(v))slot.setAttribute(key,v);"
                  "windowPatchItem(slot,spec.windowItem);return slot}"));
}

// The initial HTML has values but no listener addresses. Copy those addresses
// from a matching template before the row factory binds the existing controls.
static void adoption(struct builder *out, struct web_window_selection flags) {
    put(out,
        TEXT("function windowShape(node,pattern){"
             "if(!node||node.localName!==pattern.localName||node.namespaceURI!==pattern.namespaceURI||"
             "node.children.length!==pattern.children.length||pattern.localName==='template')return false;"
             "if(pattern.dataset.k)node.dataset.k=pattern.dataset.k;"
             "return Array.from(pattern.children).every((p,i)=>windowShape(node.children[i],p))}"
             "function windowAdopt(state,rows){for(const slot of [...state.rail.children]){"
             "const i=Number(slot.dataset.sectionPos??slot.dataset.windowPos??"
             "slot.getAttribute('aria-posinset'))-1,raw=slot.dataset.windowItem;let row=rows[i];"
             "const at=raw?.lastIndexOf(':')?? -1;let key;"
             "try{if(at>=0)key=JSON.stringify(JSON.parse(raw.slice(0,at)))+raw.slice(at)}catch{}"
             "if(!row||key===undefined||key!==windowItemKey(row.key)||slot.children.length!==1){"
             "slot.remove();continue}"));
    if (flags.pages)
        put(out, TEXT("windowMaterialize(row);"));
    if (lazy_rows(flags))
        put(out, TEXT("row=windowResolve(slot,row);"));
    put(out, TEXT("if(!windowShape(slot.firstElementChild,row.t.content.firstElementChild)){"
                  "slot.remove();continue}"
                  "slot.dataset.k='w:'+row.key;slot._plan=row.build(slot);"
                  "state.slots.set(i,slot);state.observer?.observe(slot)}}"));
}

// A row key and a depth survive inserts above the reader. Keep the old pixel as
// a fallback when the row has gone away, and restore outer lists before children.
static bool visits(struct builder *out, struct web_window_selection flags, struct slice *error) {
    static const char anchors[] = {
#embed "../../../web/src/list-window-anchor.js"
    };
    flags.heights = false;
    struct slice source =
        slice_replace((struct slice){anchors, sizeof anchors}, TEXT(",rows,i"), TEXT(",rows=next,i"));
    TRY(template_part(out, source, flags, error));
    put(out,
        TEXT("const windowVisitID=()=>routeLeaf(state[routerSlot])[0];"
             "function windowPath(node){const keys=[];for(let p=node;p;p=p.parentElement){"
             "const key=p._windowKey||p.dataset.k;if(key)keys.push(key)}return JSON.stringify(keys)}"
             "function windowPorts(visit){for(const node of "
             "document.querySelectorAll('[data-exact-list=true]')){"
             "const w=windowLists.get(node);if(w&&!node.closest('[hidden],[inert],[data-route-top=false]')"
             "&&node.getClientRects().length)visit(node,w,windowPath(node))}}"
             "let windowRetry;"
             "function windowCapture(entry){windowRetry=null;const saved=entry.windows=new Map();"
             "windowPorts((node,w,path)=>{if(node.hasAttribute('data-route-manual'))return;"
             "const {port}=w;const anchor=windowAnchor(node);"
             "saved.set(path,[port.scrollLeft,port.scrollTop,anchor])})}"
             "function windowPlace(entry){const saved=new Map(entry.windows),placed=new WeakSet;let queued=false;"
             "function place(){queued=false;if(trail[cursor]!==entry)return;"
             "windowPorts((node,w,path)=>{const manual=node.hasAttribute('data-route-manual');"
             "const old=manual?null:saved.get(path);"
             "if(placed.has(node)||!old&&entry.windows&&!manual||old&&!w.next.length)return;"
             "placed.add(node);"
             "if(node._endVisit?.(!!old))return;const {port,rail}=w;"
             "if(!old&&port!==node)return;"
             "const [x,y,anchor]=old||[node._offsets?.scrollLeft??0,node._offsets?.scrollTop??0];"
             "windowBand(node,w);"
             "let top=y;if(anchor){const [key,within,i]=anchor;"
             "const at=windowOffset(w,key,within,w.next,i);"
             "if(at!=null)top=port===node?at+(w.inset??0):scrollY+rail.getBoundingClientRect().top+at}"
             "if(port===node||anchor)port.scrollTo({top,left:x,behavior:'instant'});"
             "if(old){w.arm=false;w.seenAt=NaN;saved.delete(path)}"
             "windowBand(node,w);w.queue()});"
             "if(!saved.size)windowRetry=null}"
             // Set a new visit's starting offset before a reader can scroll the mounted rows.
             // History restores wait for the next frame to measure their saved anchors.
             "windowRetry=()=>{if(!queued){queued=true;requestAnimationFrame(place)}};"
             "if(entry.windows)windowRetry();else place()}"));
    return true;
}

// Keep a row just beyond the visible band mounted while a reach handler needs its measured bounds.
static void edges(struct builder *out, bool windowed, bool exits) {
    if (windowed)
        put(out,
            TEXT("function windowEdgePins(state,first,end,offset,height,pins){"
                 "const {node,next,offsetAt}=state,last=next.length-1;if(last<0||!node._listMargin)return;"
                 "const [before,after]=node._listMargin(height);"
                 "if(first>0&&node._startQueue&&offsetAt(1)>offset-before&&!pins.includes(0))pins.push(0);"
                 "if(last>=end&&node._edgeQueue&&(offsetAt(last)<offset+height+after||state.near?.(height,"
                 "after))"
                 "&&!pins.includes(last))pins.push(last)}"));
    put(out,
        TEXT("function listEdge(n,start,margin,fire){let pending,armed=true,end,size,second;"
             "n._listMargin=margin;const q=start?'_startQueue':'_edgeQueue';"
             "function check(){pending=false;if(!n.isConnected)return;"
             "const w=typeof windowLists==='undefined'?null:windowLists.get(n);"
             "if(w&&w.rows!==w.next)return;"
             "const rows=w?w.next:Array.from(n.children).filter(c=>c.tagName!=='TEMPLATE'"));
    if (exits)
        put(out, TEXT("&&!c.hasAttribute('data-exact-leaving')"));
    put(out, TEXT(");const "
             "len=rows.length,i=start?0:len-1,last=w?rows[i]?.key:rows[i],port=w?w.height:n.clientHeight;"
             "if(start||!w){armed||=!len||end&&(w||n.contains(end))&&(end!==last||(!start?len>size:"
             "second!==rows[1]?.key&&(len>size||w?.keys.get(second)>1)));"
             "end=last;size=len;second=rows[1]?.key}else{armed=w.arm??armed;w.arm=null}"
             "if(!last||!port)return;"
             "const "
             "b=w?w.measured?.(last)===false?0:w.slots.get(i)?.firstElementChild?.getBoundingClientRect():"
             "last.getBoundingClientRect(),[before,after]=margin(port),near=!start&&w?.near?.(port,after,"
             "true),"
             "top=b&&(!w||w.port===n?n.getBoundingClientRect().top+n.clientTop:0),"
             "within=b&&b.bottom>b.top&&(b.top<top+port+after||near&&w.total>near)&&b.bottom>top-before;"
             "if(!start&&!within&&(b!==0||!w?.slots.has(i))&&(w?.scrolling!==1||b?.bottom<=top-before))armed="
             "true;"
             "if(within&&armed){armed=false;if(fire({target:n,stopPropagation(){}})==='CommitRefused')armed="
             "true}"
             "if(!start&&w?.a&&(!armed||!(within||near&&(w.frame||!b)||w.scrolling)))w.a=null}"
             "n[q]=()=>{if(pending)return;pending=true;requestAnimationFrame(check)};"
             "n.addEventListener('scroll',n[q],{passive:true});n[q]()}"));
}

bool web_window_runtime(const struct web_projection *context, bool baked, bool exits, bool retire,
                        struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    struct web_window_selection flags = {.baked = baked, .exits = exits, .retire = retire};
    EACH (handler, plan->handlers) {
        flags.start |= handler->event == EVENT_KIND_REACHSTART;
        flags.end |= handler->event == EVENT_KIND_REACHEND;
        flags.scroll |= handler->event == EVENT_KIND_SCROLL;
    }
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        flags.images |= plan->nodes.at[i].node_type == GENERATED_NODE_TYPE_IMAGE;
        struct web_window w = window_at(plan, i);
        if (!w.active)
            continue;
        flags.document |= w.document;
        flags.element |= !w.document;
        flags.measured |= w.measured;
        flags.fixed |= !w.measured;
        flags.fragments |= w.fragments;
        flags.hold |= w.hold != 0;
        flags.padded |= w.padded;
        flags.recycle |= w.recycle;
        flags.no_recycle |= !w.recycle;
        flags.keep |= w.keep != nullptr;
        flags.estimate |= w.estimate != nullptr;
        flags.pages |= w.page.length != 0;
        flags.sections |= w.sections;
        flags.gaps |= w.foot != nullptr;
    }
    bool windowed = flags.document || flags.element;
    if (flags.start || flags.end)
        edges(out, windowed, flags.exits);
    if (!windowed)
        return true;
    flags.routes = context->route_history;
    flags.after_scroll = flags.scroll && web_viewport_source(plan);
    flags.heights = flags.routes && flags.measured;
    static const char rows[] = {
#embed "../../../web/src/list-window.js"
    };
    TRY(template_part(out, (struct slice){rows, sizeof rows}, flags, error));
    if (flags.routes)
        TRY(visits(out, flags, error));
    if (flags.scroll || flags.keep || flags.baked) {
        static const char item[] = {
#embed "../../../web/src/list-window-item.js"
        };
        put(out, (struct slice){item, sizeof item});
    }
    if (flags.keep) {
        static const char keep[] = {
#embed "../../../web/src/list-window-keep.js"
        };
        put(out, (struct slice){keep, sizeof keep});
    }
    if (flags.scroll) {
        static const char scroll[] = {
#embed "../../../web/src/list-window-scroll.js"
        };
        put(out, (struct slice){scroll, sizeof scroll});
        put(out, TEXT("function windowListen(n,fire){n._listScroll=fire}"));
    }
    if (flags.hold) {
        static const char end[] = {
#embed "../../../web/src/list-window-end.js"
        };
        TRY(template_part(out, (struct slice){end, sizeof end}, flags, error));
    }
    if (flags.fragments) {
        static const char fragment[] = {
#embed "../../../web/src/list-window-fragment.js"
        };
        TRY(template_part(out, (struct slice){fragment, sizeof fragment}, flags, error));
    }
    if (flags.measured) {
        static const char measured[] = {
#embed "../../../web/src/list-window-measured.js"
        };
        TRY(template_part(out, (struct slice){measured, sizeof measured}, flags, error));
    }
    if (flags.pages) {
        static const char pages[] = {
#embed "../../../web/src/list-window-pages.js"
        };
        TRY(template_part(out, (struct slice){pages, sizeof pages}, flags, error));
        put(out, TEXT("function windowMaterialize(row){if(!row._w||row.build)return;"
                      "Object.assign(row,row._w.emit(row._w.src[row._i],row.key))}"));
    }
    if (lazy_rows(flags)) {
        static const char lazy[] = {
#embed "../../../web/src/list-window-lazy.js"
        };
        TRY(template_part(out, (struct slice){lazy, sizeof lazy}, flags, error));
    }
    row_factories(out, flags);
    if (flags.baked)
        adoption(out, flags);
    if (flags.recycle)
        recycling(out, flags);
    return true;
}
