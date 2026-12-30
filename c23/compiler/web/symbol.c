// web/src/symbol.rs
#include "symbol.h"
#include "action-body.h"
#include "choices.h"
#include "emit-expr.h"

static bool mask_escape(void *, uint8_t c) {
    return !is_ascii_alphanumeric(c) && c != '/' && c != '-' && c != '_' && c != '.' && c != '*';
}

static bool image_template(const struct web_assets *assets, struct slice file, struct artwork *art,
                           struct slice *error) {
    const struct slice *path = slice_slice_map_get(assets->urls, file);
    const struct u32_u32_pair *size = slice_u32_u32_pair_map_get(assets->dims, file);
    if (!path || !size) {
        *error = format("Image template {} needs a width and height in pixels", file);
        return false;
    }
    struct slice url = url_encode(*path, mask_escape, nullptr);
    art->view_box = format("0 0 {} {}", size->first, size->second);
    art->mask = format("url(/{}) center/var(--exact-mask-size) no-repeat", url);
    art->content = format(
        "<image href=\"/{}\" width=\"100%\" height=\"100%\" display=\"var(--exact-original,inline)\"></image>"
        "<rect width=\"100%\" height=\"100%\" fill=\"var(--exact-template,transparent)\"></rect>",
        url);
    return true;
}

static bool symbol(const struct web_projection *context, struct slice source, struct artwork *art,
                   struct slice *error) {
    struct slice_option resolved = icons_resolve_source(context->plan, source);
    struct slice name;
    if (!slice_strip_prefix(resolved.some ? resolved.value : source, TEXT("symbol:"), &name)) {
        *error = TEXT("symbol source needs its namespace");
        return false;
    }
    struct symbols_icon_option icon = symbols_icon_parse(name);
    if (icon.some && icon.value.svg.length && !icon.value.path.length) {
        struct slice file = format("assets/{}", icon.value.svg);
        const struct slice *path = slice_slice_map_get(context->assets.urls, file);
        if (!path) {
            *error = format("Supply the declared icon file {} under the app's assets directory", file);
            return false;
        }
        struct slice size = icon.value.view_box;
        if (!slice_split_once(size, TEXT(" "), nullptr, &size)
            || !slice_split_once(size, TEXT(" "), nullptr, &size)) {
            *error = TEXT("An icon needs a viewBox with a width and height");
            return false;
        }
        // The external image applies its own viewBox origin.
        art->view_box = format("0 0 {}", size);
        art->mask = format("url(/{}) center/contain no-repeat", url_encode(*path, mask_escape, nullptr));
        art->content = TEXT("<rect width=\"100%\" height=\"100%\" fill=\"currentColor\"></rect>");
        return true;
    }
    struct symbol_path_option glyph = symbols_symbol_path_in(name, SYMBOL_SET_WEB);
    if (!glyph.some) {
        *error = format("imageSource {} has no licensed portable web glyph; supply application SVG art or a "
                        "browser image URL",
                        source);
        return false;
    }
    struct slice paint = glyph.value.filled ? format("fill=\"currentColor\" fill-rule=\"{}\"",
                                                     glyph.value.even_odd ? TEXT("evenodd") : TEXT("nonzero"))
                                            : TEXT("fill=\"none\" stroke=\"currentColor\" stroke-width=\"2\" "
                                                   "stroke-linecap=\"round\" stroke-linejoin=\"round\"");
    struct builder paths = {};
    EACH (path, slice_split(glyph.value.d, TEXT(";"))) {
        put(&paths, TEXT("<path"));
        web_attribute(&paths, TEXT("d"), *path);
        put_format(&paths, " {}></path>", paint);
    }
    art->view_box = glyph.value.view_box;
    art->content = built(&paths);
    return true;
}

struct web_symbols {
    struct json templates, table;
    struct u32_set open, drawn;
    bool published, expanded;
};

struct source_scan {
    const struct plan *plan;
    struct u32_set listed;
    bool data;
};

static void read_source(void *opaque, struct plan_code code) {
    struct source_scan *scan = opaque;
    if (scan->data || u32_set_has(scan->listed, code.offset))
        return;
    EACH (op, bytecode_instructions(plan_code(scan->plan, code))) {
        if (op->ok && op->value.op == OPCODE_STR
            && slice_starts(plan_str(scan->plan, (struct str_id){op->value.args.at[0]}), TEXT("symbol:"))) {
            scan->data = true;
            return;
        }
    }
}

static bool named_artwork(const struct web_symbols *symbols, struct slice value) {
    return slice_starts(value, TEXT("symbol:")) || json_get(&symbols->templates, value);
}

// A symbol listed on an image does not turn every URL in the app into a drawing.
// Data can choose portable art only when the plan actually carries artwork in data.
static struct web_symbols *sources(struct web_projection *context) {
    if (context->page.symbols)
        return context->page.symbols;
    const struct plan *plan = context->plan;
    struct web_symbols *symbols = context->page.symbols = allocate(sizeof *symbols);
    symbols->templates = json_member(&context->manifest->json, TEXT("web_image_templates"));
    bool declarations = plan->icons.count || (symbols->templates.kind == JSON_OBJECT
                                               && symbols->templates.object.count);
    bool has_name = false;
    EACH (text, plan->strings)
        if (slice_starts(*text, TEXT("symbol:"))) {
            has_name = true;
            break;
        }
    if (!declarations && !has_name)
        return symbols;
    struct source_scan scan = {.plan = plan};
    EACH (use, plan->component_uses)
        for (uint32_t i = 0; i < use->args.len; ++i)
            u32_set_add(&scan.listed, plan_arg(plan, use->args.start + i)->expr.offset);
    EACH (binding, plan->bindings)
        if (binding->kind == BINDING_KIND_STYLE)
            u32_set_add(&scan.listed, binding->expr.offset);
    struct u32_set slots = {};
    for (uint32_t i = 0; i < plan->slots.count; ++i)
        u32_set_add(&slots, i);
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_IMAGE)
            continue;
        uint32_t site = (uint32_t)(node - plan->nodes.at);
        EACH (binding, sites_node_bindings(plan, node)) {
            if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_IMAGE_SOURCE))
                continue;
            struct plan_value_list options = {};
            if (!web_authored_choices(plan, binding->expr, &slots, &options)) {
                u32_set_add(&symbols->open, site);
                break;
            }
            u32_set_add(&scan.listed, binding->expr.offset);
            if (!native_tables_literal_string(plan, binding->expr).some)
                EACH (option, options)
                    if (option->kind == PLAN_VALUE_STR && named_artwork(symbols, option->str))
                        u32_set_add(&symbols->drawn, site);
            break;
        }
    }
    if (!declarations && symbols->open.count)
        plan_each_code(plan, read_source, &scan);
    if (declarations || scan.data)
        EACH (site, symbols->open)
            u32_set_add(&symbols->drawn, *site);
    return symbols;
}

bool web_symbol_changes(struct web_projection *context, uint32_t site) {
    const struct nodes_row *node = &context->plan->nodes.at[site];
    if (node->node_type != GENERATED_NODE_TYPE_IMAGE
        || (!context->page.symbols && sites_literal_text(context->plan, node, GENERATED_PROP_ID_IMAGE_SOURCE).some))
        return false;
    return u32_set_has(sources(context)->drawn, site);
}

static bool artwork(const struct web_projection *context, struct slice source, struct artwork *art,
                    struct slice *error) {
    struct json templates = json_member(&context->manifest->json, TEXT("web_image_templates"));
    struct json file = json_member(&templates, source);
    if (file.kind == JSON_STRING)
        return image_template(&context->assets, file.string, art, error);
    return symbol(context, source, art, error);
}

bool web_symbol_art(struct web_projection *context, uint32_t site, struct slice source,
                    struct artwork *art, struct slice *error) {
    struct slice why;
    if (artwork(context, source, art, &why))
        return true;
    if (!web_symbol_changes(context, site) || !u32_set_has(context->page.symbols->open, site)) {
        *error = why;
        return false;
    }
    *art = (struct artwork){.view_box = TEXT("0 0 1 1")};
    return true;
}

static bool add_symbol(struct web_projection *context, struct slice name, struct slice *error) {
    struct web_symbols *symbols = context->page.symbols;
    if (json_get(&symbols->table, name))
        return true;
    struct artwork art = {};
    TRY(artwork(context, name, &art, error));
    struct json row = JSON_LIST(json_text(art.view_box), json_text(art.content));
    if (art.mask.length)
        PUSH(&row.array, json_text(art.mask));
    json_set(&symbols->table, name, row);
    return true;
}

static void data_symbols(struct web_projection *context) {
    struct web_symbols *symbols = context->page.symbols;
    if (symbols->expanded)
        return;
    symbols->expanded = true;
    const struct plan *plan = context->plan;
    struct slice ignored;
    EACH (icon, plan->icons)
        add_symbol(context, format("symbol:{}", plan_str(plan, icon->name)), &ignored);
    EACH (text, plan->strings) {
        if (slice_starts(*text, TEXT("symbol:")))
            add_symbol(context, *text, &ignored);
        else if (generated_symbol_role(*text).some)
            add_symbol(context, format("symbol:{}", *text), &ignored);
    }
    if (symbols->templates.kind == JSON_OBJECT)
        EACH (entry, symbols->templates.object)
            add_symbol(context, entry->key, &ignored);
}

static uint32_t explicit_attributes(const struct plan *plan, const struct nodes_row *node) {
    uint32_t flags = 0;
    EACH (b, sites_node_bindings(plan, node)) {
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))
            flags |= 1;
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN))
            flags |= 2;
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_TINT_COLOR))
            flags |= 4;
    }
    return flags;
}

bool web_symbol_binding(struct web_projection *context, uint32_t site, const struct bindings_row *binding,
                        uint32_t node, uint32_t value, struct slice *error) {
    struct web_symbols *symbols = context->page.symbols;
    struct web_actions *live = context->actions;
    struct plan_value_list choices = {};
    if (u32_set_has(symbols->open, site))
        data_symbols(context);
    else {
        TRY(web_finite_choices(context->plan, binding->expr, &choices));
        EACH (item, choices)
            if (item->kind == PLAN_VALUE_STR && named_artwork(symbols, item->str))
                TRY(add_symbol(context, item->str, error));
    }
    context->page.live_images = symbols->published = true;
    uint32_t flags = explicit_attributes(context->plan, &context->plan->nodes.at[site]);
    put_format(&live->values, "const v{}=", value);
    if (live->guard.length)
        put_format(&live->values, "{}?", live->guard);
    put(&live->values, TEXT("$symbolSource("));
    TRY(web_emit_expr(context, binding->expr, &live->values, error));
    put_format(&live->values, ",{})", flags & 4);
    put(&live->values, live->guard.length ? TEXT(":null;") : TEXT(";"));
    put_format(&live->updates, "if(v{}!=null){{const old=n{};n{}=$symbolPaint(old,v{},{});"
                               "if(n{}!==old)n{}.$bindSymbol?.()}}", value, node, node, value, flags, node, node);
    return true;
}

void web_image_label(const struct plan *plan, const struct nodes_row *row, uint32_t node, uint32_t value,
                     struct builder *updates) {
    put_format(updates, "{{const el=n{},s=v{},svg=el.localName==='svg',key=svg?'aria-label':'alt';",
               node, value);
    put(updates, TEXT("if(s==null)el.removeAttribute(key);else if(el.getAttribute(key)!==s)el.setAttribute(key,s);"));
    if (!(explicit_attributes(plan, row) & 3))
        put(updates, TEXT("if(svg&&el.getAttribute('aria-hidden')!==String(s===''))"
                          "el.setAttribute('aria-hidden',s==='');"));
    put_byte(updates, '}');
}

// Only compiler-authored artwork can become markup. All other names go through the image URL guard.
void web_symbol_runtime(struct web_projection *context, struct builder *script) {
    struct web_symbols *symbols = context->page.symbols;
    if (!symbols || !symbols->published)
        return;
    struct json table = symbols->table.kind == JSON_OBJECT ? symbols->table : json_object();
    put(script, TEXT("const $symbols="));
    put(script, slice_replace(json_print(table), TEXT("<"), TEXT("\\u003c")));
    put(script, TEXT(";function $symbolSource(s,tint){"
                     "if(Object.hasOwn($symbols,s))return $symbols[s];"
                     "if(/^symbol:/.test(s))return ['0 0 1 1',''];"
                     "if(tint)throw Error('tint-color needs a portable symbol');return $imageSource(s)}"
                     "function $symbolPaint(n,x,flags){"
                     "const svg=Array.isArray(x);"
                     "if(svg!==(n.localName==='svg')){"
                     "const next=svg?document.createElementNS('http://www.w3.org/2000/svg','svg'):document.createElement('img');"
                     "const alt=n.getAttribute(svg?'alt':'aria-label');"
                     "for(const {name:k,value:v}of n.attributes){"
                     "if(['src','viewBox','width','height','mask','alt','aria-label','loading','decoding'].includes(k)"
                     "||k==='role'&&!(flags&1)||k==='aria-hidden'&&!(flags&2))continue;"
                     "next.setAttribute(k,v)}"
                     "if(alt!=null)next.setAttribute(svg?'aria-label':'alt',alt);"
                     "if(svg){next.setAttribute('width','1em');next.setAttribute('height','1em');"
                     "if(!(flags&1))next.setAttribute('role','img');"
                     "if(!(flags&3)&&alt==='')next.setAttribute('aria-hidden','true')}"
                     "else{next.loading=next.fetchPriority==='high'?'eager':'lazy';next.decoding='async'}"
                     "next.$bindSymbol=n.$bindSymbol;n.replaceWith(next);n=next}"
                     "if(svg){if(n.getAttribute('viewBox')!==x[0])n.setAttribute('viewBox',x[0]);"
                     "if(x[2])n.setAttribute('mask',x[2]);else n.removeAttribute('mask');"
                     "if(n.innerHTML!==x[1])n.innerHTML=x[1]}"
                     "else if(n.getAttribute('src')!==x)n.setAttribute('src',x);return n}"));
}
