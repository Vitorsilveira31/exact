// web/src/ground.rs
#include "styles-ground.h"
#include "live-styles.h"
#include "development.h"
#include "choices.h"
#include "viewport-pointer.h"
#include "sdui.h"
#include "routes.h"
#include "route-split.h"
#include "route-scroll.h"
#include "route-modal.h"
#include "../core-link/theme-batch.h"

// A root can supply the canvas colour only if the page cannot show around or through it.
enum ground_coverage { UNRELATED, COVERS, BLOCKS };

static enum ground_coverage covers(const struct style_props *style, enum generated_style_id id) {
    struct row_value value = style_props_get(style, id);
    bool pass;
    switch (id) {
    case GENERATED_STYLE_ID_WIDTH:
    case GENERATED_STYLE_ID_MAX_WIDTH:
        pass = value.kind == ROW_VALUE_DIMENSION && value.dimension.kind == DIMENSION_PERCENT
               && value.dimension.percent == 100;
        break;
    case GENERATED_STYLE_ID_POSITION_TYPE:
        pass = value.kind == ROW_VALUE_ENUM && slice_in(value.enum_, "relative", "static");
        break;
    case GENERATED_STYLE_ID_DISPLAY:
        pass = style_mask_has(style->mask, id) && value.kind == ROW_VALUE_ENUM
               && slice_in(value.enum_, "block", "flex", "grid");
        break;
    case GENERATED_STYLE_ID_VISIBILITY:
        pass = value.kind == ROW_VALUE_ENUM && slice_is(value.enum_, "visible");
        break;
    case GENERATED_STYLE_ID_BACKGROUND_CLIP:
        pass = value.kind == ROW_VALUE_ENUM && slice_is(value.enum_, "border-box");
        break;
    case GENERATED_STYLE_ID_RESIZE:
        pass = value.kind == ROW_VALUE_ENUM && slice_in(value.enum_, "none", "vertical", "block");
        break;
    case GENERATED_STYLE_ID_TOP:
    case GENERATED_STYLE_ID_RIGHT:
    case GENERATED_STYLE_ID_BOTTOM:
    case GENERATED_STYLE_ID_LEFT:
    case GENERATED_STYLE_ID_INSET_BLOCK_START:
    case GENERATED_STYLE_ID_INSET_BLOCK_END:
    case GENERATED_STYLE_ID_INSET_INLINE_START:
    case GENERATED_STYLE_ID_INSET_INLINE_END:
    case GENERATED_STYLE_ID_MARGIN_TOP:
    case GENERATED_STYLE_ID_MARGIN_RIGHT:
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
    case GENERATED_STYLE_ID_MARGIN_LEFT:
    case GENERATED_STYLE_ID_MARGIN_INLINE_START:
    case GENERATED_STYLE_ID_MARGIN_INLINE_END:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT: {
        struct relative_unit_f32_pair_option relative = relative_get(&style->relative, id);
        pass = (!relative.some || relative.value.second == 0) && value.kind == ROW_VALUE_DIMENSION
               && value.dimension.kind == DIMENSION_POINTS && value.dimension.points == 0;
        break;
    }
    case GENERATED_STYLE_ID_OPACITY:
    case GENERATED_STYLE_ID_CLIP_PATH:
    case GENERATED_STYLE_ID_MASK_IMAGE:
    case GENERATED_STYLE_ID_TRANSFORM:
    case GENERATED_STYLE_ID_TRANSLATE:
    case GENERATED_STYLE_ID_TRANSLATE_PERCENT:
    case GENERATED_STYLE_ID_SCALE:
    case GENERATED_STYLE_ID_ROTATE:
    case GENERATED_STYLE_ID_FILTER:
    case GENERATED_STYLE_ID_ANIMATION:
    case GENERATED_STYLE_ID_ASPECT_RATIO:
    case GENERATED_STYLE_ID_PRESS_SCALE:
    case GENERATED_STYLE_ID_PRESS_OPACITY:
    case GENERATED_STYLE_ID_PRESS_OPACITY_TO:
    case GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR:
        return BLOCKS;
    default:
        return UNRELATED;
    }
    return pass ? COVERS : BLOCKS;
}

static bool whole(const struct style_props *style, bool fades, bool *opaque) {
    struct row_value row = style_props_get(style, GENERATED_STYLE_ID_BACKGROUND_COLOR);
    if (row.kind != ROW_VALUE_COLOR_VALUE)
        return false;
    struct color_value color = row.color_value;
    struct color_value_option override = roles_painted_override(color);
    if (override.some)
        color = override.value;
    if (color.kind == COLOR_VALUE_PLATFORM) {
        const struct platform_color *platform = roles_platform(color.platform);
        if (!platform || platform->web.some)
            return false;
    }
    if (color.kind == COLOR_VALUE_PROFILED)
        return false;
    uint8_t light = style_color_a(color_value_resolve(color, false));
    uint8_t dark = style_color_a(color_value_resolve(color, true));
    *opaque |= light == 255;
    return light == dark && (light == 255 || (light == 0 && !fades));
}

struct variant {
    const struct plan *plan;
    struct bindings_row binding;
    const struct plan_value *value;
    bool fades;
    bool *opaque;
};

static bool passes(void *raw) {
    struct variant *check = raw;
    struct style_props style = {};
    bool paint = check->binding.id == GENERATED_STYLE_ID_BACKGROUND_COLOR;
    if (check->value->kind == PLAN_VALUE_OPTION && !check->value->option)
        return !paint || !check->fades;
    TRY(web_read_style_binding(check->plan, &style, check->binding, check->value));
    return paint ? whole(&style, check->fades, check->opaque) : covers(&style, check->binding.id) != BLOCKS;
}

static bool always(struct web_projection *context, struct bindings_row binding, bool fades, bool *opaque) {
    struct plan_value_list choices = {};
    if (!web_finite_choices(context->plan, binding.expr, &choices))
        return false;
    EACH (value, choices) {
        struct variant check = {context->plan, binding, value, fades, opaque};
        for (uint32_t i = 0; i < context->tuples; ++i)
            TRY(theme_batch_at_bool(context->plan, i, passes, &check));
    }
    return choices.count != 0;
}

static bool varies(struct web_projection *context, const struct bindings_row *binding) {
    return web_style_follows(context, binding)
           || !unsettled_is_literal(context->plan, plan_code(context->plan, binding->expr));
}

void web_ground(struct web_projection *context, const struct nodes_row *node, struct slice tag,
                const struct style_props *style, struct slice paint, struct slice scheme, struct slice accent) {
    const struct plan *plan = context->plan;
    uint32_t site = (uint32_t)(node - plan->nodes.at);
    if (!paint.length || !slice_in(tag, "div", "main", "section", "article", "aside", "nav", "header",
                                   "footer", "form", "li", "h1", "h2", "h3", "h4", "h5", "h6")
        || web_sdui_used(plan))
        return;
    bool fades = false, opaque = false;
    struct bindings_row_list bindings = sites_node_bindings(plan, node);
    EACH (binding, bindings) {
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_POPOVER))
            return;
        fades |= bindings_row_is_style(*binding, GENERATED_STYLE_ID_TRANSITION);
    }
    if (!whole(style, fades, &opaque))
        return;
    bool live_paint = false, live_scheme = false, live_accent = false;
    // A development publication can edit the root's style at once, so the page keeps
    // following the root's declaration even when its initial value is a literal.
    bool edited = web_development(context);
    EACH (binding, bindings) {
        if (binding->kind != BINDING_KIND_STYLE)
            continue;
        enum generated_style_id id = binding->id;
        enum ground_coverage coverage = covers(style, id);
        if (coverage == BLOCKS)
            return;
        if (coverage == UNRELATED && id != GENERATED_STYLE_ID_BACKGROUND_COLOR
            && id != GENERATED_STYLE_ID_COLOR_SCHEME && id != GENERATED_STYLE_ID_ACCENT_COLOR)
            continue;
        if (web_pointer_style(context, site, id, false))
            return;
        if (!edited && !varies(context, binding))
            continue;
        if (id == GENERATED_STYLE_ID_COLOR_SCHEME)
            live_scheme = true;
        else if (id == GENERATED_STYLE_ID_ACCENT_COLOR)
            live_accent = true;
        else {
            if (!always(context, *binding, fades, &opaque))
                return;
            live_paint |= id == GENERATED_STYLE_ID_BACKGROUND_COLOR;
        }
    }
    if (!opaque)
        return;
    EACH (look, plan->looks) {
        if (look->node != site)
            continue;
        for (uint32_t i = 0; i < look->bindings.len; i++) {
            struct bindings_row binding = plan_binding(plan, look->bindings.start + i);
            if (binding.id == GENERATED_STYLE_ID_BACKGROUND_COLOR || binding.id == GENERATED_STYLE_ID_COLOR_SCHEME
                || (covers(style, binding.id) != UNRELATED && !always(context, binding, fades, &opaque)))
                return;
        }
    }
    struct builder css = {}, follow = {};
    if (live_scheme) {
        put_format(&css, "--exact-scheme:{};color-scheme:var(--exact-scheme);", scheme.length ? scheme : TEXT("unset"));
        put(&follow, TEXT("r.style.setProperty('--exact-scheme',e.style.colorScheme||'unset');"));
    } else if (scheme.length)
        put_format(&css, "color-scheme:{};", scheme);
    if (context->theme_css.length && accent.length && (live_paint || slice_contains(paint, TEXT("--exact-accent")))) {
        if (slice_is(accent, "auto"))
            put(&css, TEXT("--exact-accent:initial;--exact-accent-text:initial;"));
        else if (!slice_is(accent, "unset") && !slice_contains(accent, TEXT("--exact-accent")))
            put_format(&css, "--exact-accent:{};--exact-accent-text:{};", accent, WEB_ACCENT_TEXT);
        if (live_accent)
            put(&follow, TEXT("for(const k of ['--exact-accent','--exact-accent-text'])"
                              "r.style.setProperty(k,e.style.getPropertyValue(k)||'unset');"));
    }
    if (live_paint) {
        put_format(&css, "--exact-ground:{};background-color:var(--exact-ground)", paint);
        put(&follow, TEXT("let c=e.style.backgroundColor;r.style.setProperty('--exact-ground',c||'unset');"));
    } else
        put_format(&css, "background-color:{}", paint);
    context->page.ground_css = format("body{{{}}}", built(&css));
    if (follow.length)
        context->page.ground_script = format(
            "<script>{{const r=document.body,e=r.querySelector(':scope>:not(script)'),f=()=>{{{}}};"
            "f();new MutationObserver(f).observe(e,{{attributeFilter:['style']}});document.currentScript.remove();}}</script>",
            built(&follow));
}

// web/src/routes.rs, route_scroll.rs and route_documents.rs
struct route_calls {
    const struct plan *plan;
    bool back, push;
};

static void read_calls(void *raw, struct plan_code code) {
    struct route_calls *calls = raw;
    EACH (op, bytecode_instructions(plan_code(calls->plan, code))) {
        if (!op->ok || op->value.op != OPCODE_CALL)
            continue;
        uint64_t fn = op->value.args.at[0];
        calls->back |= fn == STDLIB_BACK || fn == STDLIB_SELECT || fn == STDLIB_RESET;
        calls->push |= fn == STDLIB_PUSH;
    }
}

bool web_joined_routes(const struct web_projection *context, bool visit_rows) {
    const struct plan *plan = context->plan;
    bool list = false, record = false, each = false;
    EACH (resource, plan->resources) {
        const struct types_row *type = plan_type(plan, resource->ty);
        if (!plan->handlers.count && slice_is(plan_str(plan, type->name), "@splitCollapsed"))
            return true;
        list |= type->kind == TYPE_KIND_LIST;
        record |= type->kind == TYPE_KIND_RECORD;
        each |= resource->each.len != 0;
    }
    if (plan->handlers.count && list && record && plan->resources.count == 2 && plan->mutations.count == 1)
        return true;
    if (!plan->router.some)
        return false;
    if (plan->handlers.count && (plan->route_splits.count || web_route_windows(plan)))
        return true;
    size_t roots = 0, tabs = 0, routes = 0;
    bool sheets = false;
    EACH (route, plan->routes) {
        if (route->notfound)
            continue;
        routes++;
        roots += !route->parent.some;
        tabs += route->tab;
        sheets |= route->presentation == ROUTE_PRESENTATION_SHEET;
    }
    struct route_calls calls = {.plan = plan};
    plan_each_code(plan, read_calls, &calls);
    bool href = false, outlet = false;
    EACH (node, plan->nodes) {
        bool key = false, back = false, split = false;
        EACH (binding, sites_node_bindings(plan, node)) {
            href |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_HREF);
            key |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_NAVIGATION_KEY);
            back |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_NAVIGATION_BACK);
            if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_NAVIGATION_SPLIT)) {
                struct slice_option width = native_tables_literal_string(plan, binding->expr);
                double n;
                split = !width.some || (slice_f64(slice_trim(width.value), &n) && isfinite(n) && n > 0);
            }
        }
        outlet |= key && back;
        if (plan->handlers.count && key && !back && split)
            return true;
    }
    bool opens = plan->handlers.count || plan->timers.count || plan->route_guards.count || (sheets && href);
    if (opens && outlet && visit_rows && (routes > 1 || calls.push))
        return true;
    if (!plan->handlers.count)
        return false;
    bool retained = roots > 1 || tabs > 1 || calls.back;
    EACH (slot, plan->slots)
        retained |= slot->owner.some;
    bool client = tabs || (!plan->resources.count && calls.back) || plan->route_guards.count
                  || plan->redirects.count || record || each;
    bool keeps_state = plan->slots.count > 1 || plan->mutations.count || calls.back;
    return retained && client && keeps_state;
}

static bool in_flow(const struct plan *plan, const struct nodes_row *node) {
    struct slice tag = sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG).value;
    if (slice_in(tag, "thead", "tbody", "tfoot", "tr"))
        return false;
    EACH (binding, sites_node_bindings(plan, node))
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_POSITION_TYPE))
            return !slice_in(native_tables_literal_string(plan, binding->expr).value, "fixed", "absolute");
    return true;
}

void web_track_page(struct web_projection *context, uint32_t site) {
    const struct plan *plan = context->plan;
    context->page.hold_pages |= in_flow(plan, &plan->nodes.at[site]);
    context->page.page_scrolls |= web_route_scroller(plan, site);
}

static bool conditional_size(const struct web_projection *context) {
    return context->split || web_declared_sheets(context) || web_has_route_modal(context->plan);
}

void web_out_of_flow(struct web_projection *context, struct slice selector) {
    put_format(&context->page.look_css, "{}{{inset-inline:0;position:fixed!important}}", selector);
    if (!conditional_size(context))
        return;
    put_format(&context->page.look_css,
               "{}[style*=\"--exact-page\"]{{width:var(--exact-page-w)!important;height:var(--exact-page-h)!important}}",
               selector);
    if (context->page.page_scrolls)
        put_format(&context->page.look_css, "{}[style*=\"--exact-page-bars\"]{{scrollbar-width:none!important}}", selector);
}

static struct slice measured_pages(const struct web_projection *context) {
    return context->split ? TEXT("[data-route-pane],[data-route-top]") : TEXT("[data-route-pane]");
}

// A modal leaves its presenter visible and a split can resize both columns.
// Only the covering selector should apply the measurement on those pages.
void web_ground_hold(const struct web_projection *context, struct builder *out) {
    if (!context->page.hold_pages || !context->plan->router.some)
        return;
    bool conditional = conditional_size(context);
    put_format(out, "{{const nav=s[{}],top=nav[1].find(t=>t[0]===nav[0])[1].at(-1)[0];"
                    "const panes=document.querySelectorAll('{}');",
               context->plan->router.value, measured_pages(context));
    put(out, TEXT("if(paint.shown!==top){for(const n of panes){const at=getComputedStyle(n);"
                  "if(at.position!=='fixed')n._box=';"));
    put(out, conditional ? TEXT("--exact-page-h:'+at.height+';--exact-page-w:'+at.width")
                         : TEXT("height:'+at.height+';width:'+at.width"));
    if (context->page.page_scrolls)
        put_format(out, "+(at.boxSizing==='content-box'?';{}':'')",
                   conditional ? TEXT("--exact-page-bars:0") : TEXT("scrollbar-width:none"));
    put(out, TEXT(";}paint.shown=top}for(const n of panes)if(n._held){"
                  "Object.assign(n,n._held);n._held=null}}"));
}

// Restore the authored attributes before each patch. Even an unstyled panel
// needs an empty style so it can relinquish its held dimensions when it returns.
void web_ground_release(const struct web_projection *context, struct builder *out) {
    if (!context->page.hold_pages || !context->plan->router.some)
        return;
    put_format(out, "for(const node of document.querySelectorAll('{}')){{"
                    "const attrs={{style:'',}};if(node.hasAttribute('style'))attrs.style=node.getAttribute('style');"
                    "const row={{attrs,inert:{}}};",
               measured_pages(context), context->split ? TEXT("node.dataset.routeTop==='false'")
                                                       : TEXT("node.dataset.routePane===''"));
    put(out, TEXT("if(row.inert&&node._box){node._held=row.attrs;"
                  "node.setAttribute('style',row.attrs.style+node._box)}}"));
}

// web/src/output.rs. Keep the inactive visit mounted without giving it input or scroll range.
void web_ground_routes(struct web_projection *context) {
    const struct plan *plan = context->plan;
    struct web_page *page = &context->page;
    page->joined_height = web_joined_routes(context, page->visit_rows);
    if (!page->visit_rows || page->static_routes || context->split)
        return;
    bool tabs = false;
    for (uint32_t site = 0; site < plan->nodes.count; site++) {
        const struct nodes_row *node = &plan->nodes.at[site];
        bool tab = slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE).value, "tabpanel");
        tabs |= tab;
        if (tab || web_split_pane(plan, site))
            web_track_page(context, site);
    }
    page->hold_pages &= page->joined_height;
    bool overlay = web_declared_sheets(context) || web_has_route_modal(plan);
    struct slice covered = overlay
        ? TEXT("[data-route-pane=\"\"][inert]:not(:has(+[data-route-modal]:not([inert],[navigationpresentation=fullscreen])))")
        : TEXT("[data-route-pane=\"\"][inert]");
    if (web_declared_sheets(context))
        covered = format("{}:not([data-exact-presenter])", covered);
    const struct slice inactive = TEXT("[role=tabpanel]:has(>[data-route-pane=\"\"][inert])"
                                       ":not(:has(>[data-route-pane]:not([data-route-pane=\"\"][inert])))");
    struct builder *css = &page->look_css;
    put_format(css, "@layer{{:where({}){{visibility:hidden}}"
                    "[data-route-pane]{{transition-behavior:normal!important}}"
                    "{}{{clip-path:polygon(0 0)!important}}", covered, covered);
    if (tabs)
        put_format(css, "{}{{pointer-events:none!important}}", inactive);
    put_byte(css, '}');
    if (page->hold_pages) {
        put(css, TEXT("@layer{"));
        web_out_of_flow(context, covered);
        if (tabs)
            put_format(css, "{}{{position:fixed!important;clip-path:polygon(0 0)!important}}", inactive);
        put_byte(css, '}');
    }
}
