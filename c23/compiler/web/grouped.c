// web/src/grouped.rs
#include "projection.h"
#include "actions.h"
#include "list-window.h"
#include "live-styles.h"

static struct slice grouped_length(struct slice name);

static struct slice cards(struct slice list, bool windowed) {
    if (windowed)
        return format(":is({},{}>[data-k=window-rail]>[data-section-pos])>section>div", list, list);
    return format("{}>section>div", list);
}

static struct slice sibling(struct slice step, struct slice test) {
    return format(":has({}:not([data-exact-item]){},{}[data-exact-item]>{})", step, test, step, test);
}

static void grouped_sheet(struct web_page *page, const struct plan *plan) {
    if (page->grouped_css)
        return;
    page->grouped_css = true;
    const struct color_role *separator = metrics_role_of(roles_role(TEXT("-exact-separator")).value);
    double light = (separator->neutral_light & 255) * 100.0 / 255.0;
    double dark = (separator->neutral_dark & 255) * 100.0 / 255.0;
    put_format(
        &page->look_css,
        "[data-exact-list-style]{{--exact-background:Canvas;--exact-label:CanvasText;"
        "--exact-secondary-label:color-mix(in srgb,CanvasText 72%,Canvas);--exact-tertiary-label:GrayText;"
        "--exact-separator:light-dark(color-mix(in srgb,CanvasText {:.3}%,transparent),"
        "color-mix(in srgb,CanvasText {:.3}%,transparent))}}",
        light, dark);
    bool windowed = web_list_windows(plan);
    bool inset = false, top = false, title = false, disclosure = false;
    EACH (binding, plan->bindings) {
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_LIST_STYLE)) {
            struct slice_option literal = native_tables_literal_string(plan, binding->expr);
            inset |= !literal.some || slice_is(literal.value, "inset-grouped");
        } else if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_GROUPED_ROW_SEPARATOR)) {
            struct plan_value_option marker = computed_scalar_value(plan, binding->expr);
            title |= marker.some && marker.value.kind == PLAN_VALUE_BOOL && !marker.value.bool_;
        } else if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_SEMANTIC_TAG))
            disclosure |= slice_is(native_tables_literal_string(plan, binding->expr).value, "details");
        else if (binding->kind == BINDING_KIND_STYLE && binding->written)
            top |= binding->id == GENERATED_STYLE_ID_BORDER_WIDTH_TOP
                   || binding->id == GENERATED_STYLE_ID_BORDER_STYLE_TOP;
    }
    struct builder *css = &page->look_css;
    if (windowed)
        put(css, TEXT("[data-section-pos]:not([data-section-pos='1'])>section{margin-top:var(--exact-section-"
                      "top)!important}"
                      "[data-section-pos]:not([data-section-end])>section::after{content:\"\";display:block;"
                      "margin-bottom:var(--exact-section-gap,0px)}"));
    struct slice hidden = TEXT(":is([style*='display:none;'],[style*='display: none;'])");
    put_format(css, "[data-exact-item]{{display:contents}}[data-exact-item]:has(>{}){{display:none}}",
               hidden);
    if (inset) {
        struct slice surface = cards(TEXT("[data-exact-list-style=inset-grouped]"), windowed);
        put_format(css,
                   "{}:not(:has(>:not(template,[data-exact-leaving]))){{border-style:none!important}}"
                   "@supports(corner-shape:superellipse(2)){{{}:has(>[data-exact-grouped-row],>[data-exact-"
                   "item]>[data-exact-grouped-row])"
                   "{{border-radius:calc({} * 1.52)!important;corner-shape:superellipse(1.6)}}}}",
                   surface, surface, grouped_length(TEXT("-exact-grouped-card-radius")));
    }
    put(css, TEXT(":where([dir=ltr],[dir=auto]:dir(ltr),[style^='direction:ltr;'],[style*=';direction:ltr;'])"
                  "{--exact-separator-origin:0%;--exact-separator-sign:1}"
                  ":where([dir=rtl],[dir=auto]:dir(rtl),[style^='direction:rtl;'],[style*=';direction:rtl;'])"
                  "{--exact-separator-origin:100%;--exact-separator-sign:-1}"
                  "[data-exact-grouped-row]{--exact-separator-bottom:0px;--exact-separator-lead:0px}"));
    struct slice card = cards(TEXT("[data-exact-list-style]"), windowed);
    struct slice shown = format(":not({},template,[data-exact-leaving])", hidden);
    struct builder adjacent = {};
    put(&adjacent, sibling(TEXT("~"), shown));
    if (top) {
        struct slice edge =
            format("{}:is([data-exact-grouped-row~=top],:is(:not([data-exact-grouped-row]),[data-exact-"
                   "grouped-row~=top-asked]):is([style*='border-top-width:'],[style*='border-top-style:']))",
                   shown);
        struct builder skip = {}, step = {};
        for (uint32_t i = 0; i <= 2; i++) {
            put_byte(&step, '+');
            put_format(&adjacent, ":not({}{})", built(&skip), sibling(built(&step), edge));
            put(&skip, sibling(built(&step), format(":is({},template)", hidden)));
            put_byte(&step, '*');
        }
    }
    struct slice eligible =
        format(":is({}>{}[data-exact-grouped-row],{}>[data-exact-item]{}>[data-exact-grouped-row]){}"
               ":not([data-exact-grouped-row~=bottom],[aria-hidden=true],"
               "[data-exact-grouped-row~=bottom-asked]:is([style*='border-bottom-width:'],[style*='border-"
               "bottom-style:']))",
               card, built(&adjacent), card, built(&adjacent), shown);
    put(css, eligible);
    put(css,
        TEXT(
            "{background-image:linear-gradient(var(--exact-separator),var(--exact-separator)),none!important;"
            "background-origin:content-box,padding-box!important;background-clip:padding-box,border-box!"
            "important;"
            "background-size:calc(100% + 100vw) 1px,auto!important;background-repeat:no-repeat!important;"
            "background-position:calc(var(--exact-separator-origin,0%) + var(--exact-separator-sign,1) * "
            "var(--exact-separator-lead)) calc(100% + var(--exact-separator-bottom)),0 0!important}"));
    if (title) {
        struct slice anchor = format("[data-exact-grouped-title]:not([data-exact-anchor],{})", hidden);
        struct slice follows =
            format("{}:not([data-exact-grouped-row~=placed],:has([style*='position:absolute']:not([data-"
                   "exact-grouped-row] [style*='position:relative'] *))):has({})",
                   eligible, anchor);
        put_format(css,
                   "@supports(left:anchor(start)){{{}{{anchor-name:--exact-title}}"
                   "{}{{position:relative;background-size:0 0,auto!important}}"
                   "{}::after{{content:'';position:absolute;bottom:0;height:1px;inset-inline:anchor(--exact-"
                   "title start) 0;"
                   "pointer-events:none;background:linear-gradient(var(--exact-separator),var(--exact-"
                   "separator))}}}}",
                   anchor, follows, follows);
    }
    if (disclosure)
        put_format(css, "{} details[data-exact-grouped-row]{{--exact-separator-lead:{}}}", card,
                   grouped_length(TEXT("-exact-grouped-row-inset")));
}

static const struct nodes_row *group_parent(const struct plan *plan, const struct nodes_row *node) {
    if (!node)
        return nullptr;
    struct u32_option parent = plan_layout_parent(plan, node);
    return parent.some ? &plan->nodes.at[parent.value] : nullptr;
}

static struct slice grouped_length(struct slice name) {
    struct sheet_metric_option metric = metrics_sheet(name);
    if (!metric.some)
        return TEXT("0px");
    struct metric_value value = sheet_metric_value(&metric.value, METRICS_COLUMN_NEUTRAL);
    if (value.kind == METRIC_VALUE_NUMBER)
        return format("{}px", value.number);
    if (value.kind == METRIC_VALUE_TEXT) {
        struct relative_unit_option unit = relative_named_length(value.text);
        if (unit.some) {
            struct env_env env = env_env_default();
            double rem = relative_unit_basis(&unit.value, MEDIUM, MEDIUM, 1, &env) / MEDIUM;
            return format("{}rem", rem);
        }
    }
    return TEXT("0px");
}

void grouped_symbol_attr(struct web_projection *context, const struct nodes_row *node, struct slice source) {
    struct web_page *page = &context->page;
    if (!page->grouped_css || !slice_strip_prefix(source, TEXT("symbol:"), &source))
        return;
    const struct nodes_row *parent = group_parent(context->plan, node);
    if (!parent)
        return;
    bool row = false;
    EACH (binding, sites_node_bindings(context->plan, parent))
        row |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_GROUPED_ROW_SEPARATOR);
    if (!row)
        return;
    slice_strip_prefix(source, TEXT("sf/"), &source);
    if (slice_in(source, "forward-chevron", "chevron.forward", "chevron.right", "checkmark")) {
        web_attribute(&page->markup, TEXT("data-exact-grouped-symbol"), TEXT("accessory"));
        return;
    }
    EACH (binding, sites_node_bindings(context->plan, node))
        if (binding->written && binding->kind == BINDING_KIND_STYLE
            && (binding->id == GENERATED_STYLE_ID_WIDTH || binding->id == GENERATED_STYLE_ID_HEIGHT
                || binding->id == GENERATED_STYLE_ID_OBJECT_FIT))
            return;
    web_attribute(&page->markup, TEXT("data-exact-grouped-symbol"), TEXT("lead"));
    if (!page->grouped_symbols) {
        page->grouped_symbols = true;
        put_format(&page->look_css,
                   "[data-exact-grouped-row]:has(>[data-exact-grouped-symbol=lead]:first-child)"
                   ":has(>:nth-child(2):not([data-exact-grouped-symbol=accessory]))"
                   "{{--exact-separator-lead:calc({} + var(--exact-row-gap,{}) + {})}}",
                   grouped_length(TEXT("-exact-grouped-symbol-width")),
                   grouped_length(TEXT("-exact-grouped-row-gap")),
                   grouped_length(TEXT("-exact-grouped-symbol-gap")));
    }
}

bool grouped_marker(struct web_projection *context, const struct nodes_row *node, uint32_t site,
                    const struct plan_value *value, struct slice *error) {
    struct builder *out = &context->page.markup;
    if (value->kind != PLAN_VALUE_BOOL) {
        *error = TEXT("The grouped separator needs a literal Boolean");
        return false;
    }
    if (!value->bool_) {
        put(out, TEXT(" data-exact-grouped-title"));
        return true;
    }
    bool top = false, bottom = false, placed = false;
    bool top_asked = false, bottom_asked = false;
    struct slice gap = {}, padding = {};
    EACH (b, sites_node_bindings(context->plan, node)) {
        if (b->kind != BINDING_KIND_STYLE)
            continue;
        if (b->id == GENERATED_STYLE_ID_PADDING_BOTTOM
            || (b->written && b->id == GENERATED_STYLE_ID_COLUMN_GAP)) {
            struct plan_value_option fixed = computed_scalar_value(context->plan, b->expr);
            struct slice text, reason;
            if (fixed.some && web_style_value(context, node, *b, fixed.value, 0, &text, &reason)
                && !slice_contains(text, TEXT("%")) && !slice_contains(text, TEXT("<"))
                && !slice_is(text, "unset")) {
                if (b->id == GENERATED_STYLE_ID_COLUMN_GAP)
                    gap = text;
                else if (!slice_is(text, "0px"))
                    padding = text;
            }
        }
        if (!b->written)
            continue;
        bool upper =
            b->id == GENERATED_STYLE_ID_BORDER_WIDTH_TOP || b->id == GENERATED_STYLE_ID_BORDER_STYLE_TOP;
        bool lower = b->id == GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM
                     || b->id == GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM;
        if (upper || lower) {
            struct plan_value_option v = computed_scalar_value(context->plan, b->expr);
            if (!v.some) {
                top_asked |= upper;
                bottom_asked |= lower;
            } else if ((v.value.kind != PLAN_VALUE_OPTION || v.value.option)
                       && !style_unsets(b->id, &v.value)) {
                top |= upper;
                bottom |= lower;
            }
        }
        bottom |= b->id == GENERATED_STYLE_ID_BACKGROUND_IMAGE;
        placed |= b->id == GENERATED_STYLE_ID_POSITION_TYPE;
    }
    struct slice_list flags = {};
    if (top)
        PUSH(&flags, TEXT("top"));
    else if (top_asked)
        PUSH(&flags, TEXT("top-asked"));
    if (bottom)
        PUSH(&flags, TEXT("bottom"));
    else if (bottom_asked)
        PUSH(&flags, TEXT("bottom-asked"));
    if (padding.length)
        PUSH(&flags, format("p{}", site));
    if (gap.length)
        PUSH(&flags, format("g{}", site));
    if ((gap.length || padding.length) && u32_set_add(&context->page.grouped_lengths, site)) {
        if (padding.length)
            put_format(&context->page.look_css,
                       "[data-exact-grouped-row~=p{}]{{--exact-separator-bottom:{}}}", site, padding);
        if (gap.length)
            put_format(&context->page.look_css, "[data-exact-grouped-row~=g{}]{{--exact-row-gap:{}}}", site,
                       gap);
    }
    if (placed)
        PUSH(&flags, TEXT("placed"));
    web_attribute(out, TEXT("data-exact-grouped-row"), slice_join(flags, TEXT(" ")));
    return true;
}

// Computed IDs can claim the name of any generated header, even a copy.
static bool header_references(const struct plan *plan) {
    EACH (binding, plan->bindings) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_ID))
            continue;
        struct slice_option id = native_tables_literal_string(plan, binding->expr);
        if (!id.some || slice_starts(id.value, TEXT("_exact_group_")))
            return false;
    }
    return true;
}

static bool hidden_style(struct slice css) {
    if (!slice_contains(css, TEXT("display:none")) && !slice_contains(css, TEXT("visibility:")))
        return false;
    EACH (rule, slice_split(css, TEXT(";")))
        if (slice_in(*rule, "display:none", "visibility:hidden", "visibility:collapse"))
            return true;
    return false;
}

static bool changing(const struct plan *plan, const struct nodes_row *node) {
    EACH (binding, sites_node_bindings(plan, node)) {
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
            || bindings_row_is_prop(*binding, GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN)
            || bindings_row_is_prop(*binding, GENERATED_PROP_ID_INERT)
            || (binding->kind == BINDING_KIND_STYLE
                && (binding->id == GENERATED_STYLE_ID_DISPLAY
                    || binding->id == GENERATED_STYLE_ID_VISIBILITY))) {
            if (!computed_scalar_value(plan, binding->expr).some)
                return true;
        }
    }
    return false;
}

// The stack follows the rendered tree. A component, slot or conditional region
// can contribute children without adding a parent to that tree.
struct web_group_part web_group_begin(struct web_projection *context, uint32_t site, struct slice tag,
                                      bool list, struct slice_option role) {
    struct web_group_part part = {};
    struct web_page *page = &context->page;
    struct web_groups *stack = &page->groups;
    struct web_group *parent = stack->count ? &stack->at[stack->count - 1] : nullptr;
    if (!list && (!parent || !(parent->list || parent->section || parent->card)))
        return part;
    if (parent && parent->depth + 1 != context->depth)
        parent = nullptr;
    const struct plan *plan = context->plan;
    const struct nodes_row *node = &plan->nodes.at[site];
    struct web_group current = {.site = site, .depth = context->depth, .hidden = page->hidden};
    bool live = web_changing_branch(context);
    page->grouped_refresh |= live || changing(plan, node);
    if (list) {
        if (!page->grouped_css)
            page->grouped_references = header_references(plan);
        grouped_sheet(page, plan);
        current.listed = role.some && slice_is(role.value, "list");
        if (current.listed)
            part.role = TEXT("group");
        struct slice_option fixed = sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
        current.list = current.listed || !fixed.some;
    }
    if (parent && parent->list && slice_is(tag, "section")) {
        current.section = true;
        current.listed = parent->listed;
    } else if (parent && parent->section) {
        if (slice_is(tag, "header") && page->grouped_references) {
            struct slice_option id = sites_literal_text(plan, node, GENERATED_PROP_ID_ID);
            struct slice name = id.some ? id.value : format("_exact_group_{}", site);
            bool copy = !u32_set_add(&page->grouped_headers, site);
            if (copy)
                name = format("{}@{}", name, ++page->grouped_copies);
            parent->header = name;
            part.label = name;
            part.name = TEXT("id");
            part.override_id = id.some;
            part.copy = live;
        } else if (slice_is(tag, "div")
                   && !sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG).some) {
            current.card = true;
            current.listed = parent->listed;
            part.role = current.listed ? TEXT("list") : TEXT("group");
            if (parent->header.length) {
                part.name = TEXT("aria-labelledby");
                part.label = parent->header;
            }
        }
    } else if (parent && parent->card) {
        current.row = true;
        struct slice item_role = parent->listed ? TEXT("listitem") : TEXT("none");
        bool plain =
            (node->node_type == GENERATED_NODE_TYPE_VIEW || node->node_type == GENERATED_NODE_TYPE_TEXT)
            && !sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG).some;
        if (plain
            && (!role.some
                || slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE).value,
                            "listitem"))
            && !list)
            part.role = item_role;
        else {
            current.wrap = true;
            struct builder *out = &page->markup;
            put_format(out, "<div data-exact-item role=\"{}\"", item_role);
            current.offset = out->length;
            put_byte(out, '>');
        }
    }
    if (current.list || current.section || current.card || current.row)
        PUSH(stack, current);
    return part;
}

void web_group_attributes(struct web_projection *context, struct web_group_part part) {
    struct web_page *page = &context->page;
    struct builder *out = &page->markup;
    if (part.role.length) {
        web_attribute(out, TEXT("role"), part.role);
        if (slice_is(part.role, "list"))
            page->groups.at[page->groups.count - 1].offset = out->length - sizeof("list");
    }
    if (part.name.length)
        web_attribute(out, part.name, part.label);
    if (part.copy)
        put(out, TEXT(" data-exact-group-header"));
}

static void insert(struct builder *out, uint32_t offset, struct slice value) {
    uint32_t tail = out->length - offset;
    put_bytes(out, ' ', value.length);
    memmove(out->at + offset + value.length, out->at + offset, tail);
    memcpy(out->at + offset, value.at, value.length);
}

void web_group_visibility(struct web_projection *context, struct slice css, bool excluded) {
    struct web_groups groups = context->page.groups;
    const struct web_group *row = &groups.at[groups.count - 1];
    if (!row->row || row->depth != context->depth)
        return;
    struct web_group *card = &groups.at[groups.count - 2];
    if (excluded || hidden_style(css)) {
        if (row->wrap)
            insert(&context->page.markup, row->offset, TEXT(" aria-hidden=\"true\""));
    } else if (card->hidden == row->hidden)
        card->visible = true;
}

void web_grouped_end(struct web_projection *context, uint32_t site) {
    struct web_groups *stack = &context->page.groups;
    if (!stack->count)
        return;
    struct web_group group = stack->at[stack->count - 1];
    if (group.site != site || group.depth != context->depth)
        return;
    stack->count--;
    struct builder *out = &context->page.markup;
    if (group.card && group.listed && !group.visible) {
        insert(out, group.offset, TEXT("g"));
        memcpy(out->at + group.offset, "group", 5);
    }
    if (group.wrap)
        put(out, TEXT("</div>"));
}

void web_grouped_refresh(const struct web_projection *context, struct builder *script) {
    if (!context->page.grouped_css)
        return;
    bool windowed = web_list_windows(context->plan);
    if (!context->page.grouped_refresh && !windowed)
        return;
    put(script,
        TEXT("paint.$groupWindow||=g=>{"
             "const "
             "r=g.dataset.exactGroupRole,listed=r===undefined?g.getAttribute('role')==='group':r==='list';"
             "if(r!==undefined&&g.getAttribute('role')!==(listed?'group':r))g.setAttribute('role',listed?'"
             "group':r);"
             "for(const c of "
             "g.querySelectorAll(':is(:scope,:scope>[data-k=window-rail]>[data-section-pos])>section>div:is(["
             "role=list],[role=group])')){"
             "const h=c.parentNode.querySelector(':scope>header[data-exact-group-header]');"
             "if(h){if(!h.$group){paint.$group=(paint.$group||0)+1;h.$group=h.id+='@r'+paint.$group}"
             "if(c.getAttribute('aria-labelledby')!==h.id)c.setAttribute('aria-labelledby',h.id)}"
             "let any=false;for(const w of c.children){if(!w.matches('[role=listitem],[role=none]'))continue;"
             "const wrap=w.hasAttribute('data-exact-item'),e=wrap?w.firstElementChild:w;"
             "const "
             "hidden=e.inert||e.hidden||e.getAttribute('aria-hidden')==='true'||e.style.display==='none'||"
             "e.style.visibility==='hidden'||e.style.visibility==='collapse';"
             "if(wrap&&hidden!==(w.getAttribute('aria-hidden')==='true'))"
             "hidden?w.setAttribute('aria-hidden','true'):w.removeAttribute('aria-hidden');"
             "const "
             "role=listed?'listitem':'none';if(w.getAttribute('role')!==role)w.setAttribute('role',role);if(!"
             "hidden)any=true}"
             "const "
             "role=listed&&any?'list':'group';if(c.getAttribute('role')!==role)c.setAttribute('role',role)}};"
             "document.querySelectorAll('[data-exact-list-style]').forEach(paint.$groupWindow);"));
}
