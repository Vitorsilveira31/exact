// web/src/head.rs and plan/kernel-helpers/src/head.rs
#include "head.h"
#include "publish.h"
#include "actions.h"
#include "emit-expr.h"
#include "route-split.h"

static bool reads_state(const struct plan *plan, struct plan_code code) {
    EACH (step, bytecode_input_instructions(plan, plan_code(plan, code))) {
        if (!step->ok)
            continue;
        switch (step->value.op) {
        case OPCODE_LOAD_SLOT:
        case OPCODE_LOAD_RESOURCE:
        case OPCODE_CURRENT_RESOURCE:
        case OPCODE_PENDING_RESOURCE:
        case OPCODE_FAILED_RESOURCE:
        case OPCODE_FAILURE_RESOURCE:
        case OPCODE_PENDING_MUTATION:
        case OPCODE_FAILED_MUTATION:
        case OPCODE_FAILURE_MUTATION:
        case OPCODE_PENDING_KEY:
            return true;
        default:
            break;
        }
    }
    return false;
}

// The browser needs one viewport policy before the first layout, even across hidden branches.
static bool viewport_content(struct web_projection *context, struct slice *out, struct slice *error) {
    const struct plan *plan = context->plan;
    struct json fit = json_member(&context->manifest->json, TEXT("web_viewport_fit"));
    bool declared = fit.kind == JSON_STRING;
    struct slice selected = declared ? fit.string : (struct slice){}, widget = {};
    if (declared && !slice_in(selected, "auto", "contain", "cover")) {
        *error = TEXT("Use auto, contain or cover for web_viewport_fit");
        return false;
    }
    const struct nodes_row *root = nullptr;
    EACH (node, plan->nodes) {
        if (!root && !node->parent.some)
            root = node;
        EACH (binding, sites_node_bindings(plan, node)) {
            if (binding->kind != BINDING_KIND_PROP)
                continue;
            bool policy = binding->id == GENERATED_PROP_ID_VIEWPORT_FIT;
            if (!policy && binding->id != GENERATED_PROP_ID_INTERACTIVE_WIDGET)
                continue;
            if (!policy && node != root) {
                *error = TEXT("interactive-widget belongs on the first root of a standalone document");
                return false;
            }
            struct slice name = policy ? TEXT("viewport-fit") : TEXT("interactive-widget");
            if (reads_state(plan, binding->expr)) {
                if (policy && declared && !node->parent.some && !node->arm.some)
                    continue;
                *error = format("{} needs constant document metadata", name);
                return false;
            }
            struct plan_value value;
            TRY(web_evaluate(context, binding->expr, &value, error));
            struct slice *setting = policy ? &selected : &widget;
            if (value.kind != PLAN_VALUE_STR || (setting->length && !slice_equal(*setting, value.str))
                || !(policy ? slice_in(value.str, "auto", "contain", "cover")
                            : slice_in(value.str, "resizes-content", "resizes-visual", "overlays-content"))) {
                *error = format("{} conflicts or has an invalid value", name);
                return false;
            }
            *setting = value.str;
        }
    }
    struct builder suffix = {};
    if (selected.length)
        put_format(&suffix, ",viewport-fit={}", selected);
    if (widget.length)
        put_format(&suffix, ",interactive-widget={}", widget);
    *out = built(&suffix);
    return true;
}

// A viewport declaration cannot hide the browser's system bars. Report each authored
// request alongside any document policy conflict, even on a different route.
bool web_viewport_meta(struct web_projection *context, struct slice *out, struct slice *error) {
    const struct plan *plan = context->plan;
    struct builder findings = {};
    for (uint32_t site = 0; site < plan->nodes.count; site++) {
        EACH (binding, sites_node_bindings(plan, &plan->nodes.at[site])) {
            if (binding->kind != BINDING_KIND_PROP || binding->id != GENERATED_PROP_ID_SYSTEM_BARS_HIDDEN)
                continue;
            if (findings.length)
                put_byte(&findings, '\n');
            put(&findings, TEXT("property systemBarsHidden projection: "
                                "this property needs host behaviour beyond an HTML attribute"));
            if (context->sites && context->sources && site < context->sites->nodes.count) {
                struct syntax_span span = context->sites->nodes.at[site].span;
                if (span.source_id < context->sources->paths.count) {
                    struct slice source = context->sources->paths.at[span.source_id];
                    struct slice_option path = path_strip_prefix(source, context->directory);
                    put_format(&findings, " ({}:{}:{})", path.some ? path.value : source, span.line, span.col);
                }
            }
        }
    }
    struct slice metadata = {};
    if (!viewport_content(context, out, &metadata)) {
        if (findings.length)
            put_byte(&findings, '\n');
        put(&findings, metadata);
    }
    if (!findings.length)
        return true;
    *error = built(&findings);
    return false;
}

static struct slice field_name(enum generated_prop_id id) {
    switch (id) {
    case GENERATED_PROP_ID_HEAD_TITLE:
        return TEXT("title");
    case GENERATED_PROP_ID_HEAD_DESCRIPTION:
        return TEXT("description");
    case GENERATED_PROP_ID_HEAD_IMAGE:
        return TEXT("image");
    case GENERATED_PROP_ID_HEAD_CANONICAL:
        return TEXT("canonical");
    case GENERATED_PROP_ID_HEAD_ROBOTS:
        return TEXT("robots");
    case GENERATED_PROP_ID_HEAD_STATUS:
        return TEXT("status");
    default:
        return (struct slice){};
    }
}

static struct web_field *destination(struct web_page *page, enum generated_prop_id id) {
    switch (id) {
    case GENERATED_PROP_ID_HEAD_TITLE:
        return &page->title;
    case GENERATED_PROP_ID_HEAD_DESCRIPTION:
        return &page->description;
    case GENERATED_PROP_ID_HEAD_IMAGE:
        return &page->image;
    case GENERATED_PROP_ID_HEAD_CANONICAL:
        return &page->canonical;
    case GENERATED_PROP_ID_HEAD_ROBOTS:
        return &page->robots;
    case GENERATED_PROP_ID_HEAD_STATUS:
        return &page->status;
    default:
        return nullptr;
    }
}

static bool field_value(struct web_projection *context, uint32_t site, enum generated_prop_id id,
                        const struct plan_value *value, struct slice *out, struct slice *error) {
    if (id == GENERATED_PROP_ID_HEAD_STATUS) {
        if (value->kind != PLAN_VALUE_NUMBER || !(value->number >= 0 && value->number <= UINT16_MAX)
            || (uint16_t)value->number != value->number) {
            *error = TEXT("Use an integer status in head");
            return false;
        }
        *out = format("{}", (uint32_t)value->number);
        return true;
    }
    if (value->kind != PLAN_VALUE_STR) {
        *error = format("Use text for head.{}", field_name(id));
        return false;
    }
    if (id == GENERATED_PROP_ID_HEAD_IMAGE) {
        TRY(web_image_url(context, value->str, true, out, error));
        web_asset_request(&context->assets, value->str, site);
        return true;
    }
    struct url_refusal why;
    if (id == GENERATED_PROP_ID_HEAD_CANONICAL
        && !url_admit_url_scheme(value->str, URL_SINK_HREF, (struct slice_list){}, &why)) {
        *error = TEXT("Use an HTTP, HTTPS or relative URL for head.canonical");
        return false;
    }
    *out = value->str;
    return true;
}

// All competing nodes need a marker when any one of them can change. A fixed
// document title alone does not require the reader in an interactive page.
static bool head_changes(const struct plan *plan) {
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_HEAD)
            continue;
        if (node->arm.some)
            return true;
        EACH (binding, sites_node_bindings(plan, node))
            if (reads_state(plan, binding->expr))
                return true;
    }
    return false;
}

bool web_head_node(struct web_projection *context, uint32_t site, struct slice *error) {
    struct web_page *page = &context->page;
    const struct nodes_row *node = &context->plan->nodes.at[site];
    if (!page->head_checked && context->actions) {
        page->head_checked = true;
        const struct web_recording *options = context->recording;
        page->live_head = (!options || (!options->has_fragment && !options->embed))
                          && head_changes(context->plan);
    }
    bool live = page->live_head && context->actions;
    if (live)
        put(&page->markup, TEXT("<template data-head"));
    EACH (binding, sites_node_bindings(context->plan, node)) {
        enum generated_prop_id id = binding->id;
        struct web_field *field = destination(page, id);
        if (binding->kind != BINDING_KIND_PROP || !field) {
            *error = format("head property {} needs its document projection", binding->id);
            return false;
        }
        if (live)
            u32_set_add(&page->head_fields, id);
        if (live && web_defer_binding(context, binding->expr))
            continue;
        struct plan_value evaluated;
        TRY(web_evaluate(context, binding->expr, &evaluated, error));
        struct slice value;
        TRY(field_value(context, site, id, &evaluated, &value, error));
        // Resolve each field independently. The later node wins a tie at the same depth.
        if (!web_head_hidden(context) && field->depth <= context->depth) {
            struct web_field candidate = {.value = value, .depth = context->depth, .set = true};
            if (!page->covered)
                *field = candidate;
            else if (context->split)
                web_split_head(context, field, candidate);
        }
        if (live)
            web_attribute(&page->markup, format("data-head-{}", field_name(id)), value);
    }
    if (live) {
        TRY(web_live_node(context, site, TEXT("template"), error));
        put(&page->markup, TEXT("></template>"));
    }
    return true;
}

bool web_head_binding(struct web_projection *context, const struct bindings_row *binding, uint32_t node,
                      uint32_t value, struct builder *values, struct builder *updates, struct slice guard,
                      struct slice *error) {
    struct slice field = field_name(binding->id);
    if (!field.length) {
        *error = TEXT("Unknown head field");
        return false;
    }
    put_format(values, "const v{}=", value);
    if (guard.length)
        put_format(values, "{}?", guard);
    bool image = binding->id == GENERATED_PROP_ID_HEAD_IMAGE;
    bool canonical = binding->id == GENERATED_PROP_ID_HEAD_CANONICAL;
    context->page.live_preview |= image;
    context->page.live_canonical |= canonical;
    if (image || canonical)
        put(values, image ? TEXT("$headImage(") : TEXT("$headHref("));
    TRY(web_emit_expr(context, binding->expr, values, error));
    if (image || canonical)
        put_byte(values, ')');
    put(values, guard.length ? TEXT(":null;") : TEXT(";"));
    put_format(updates,
               "if(v{}!=null&&n{}.getAttribute('data-head-{}')!==String(v{}))"
               "n{}.setAttribute('data-head-{}',v{});",
               value, node, field, value, node, field, value);
    return true;
}

bool web_script_branch(struct slice *source, struct slice begin, struct slice end, bool choose,
                       struct slice *error) {
    struct builder selected = {};
    struct slice rest = *source, left, yes, no;
    while (slice_split_once(rest, begin, &left, &rest)) {
        if (!slice_split_once(rest, TEXT("/*}else{*/"), &yes, &rest)
            || !slice_split_once(rest, end, &no, &rest)) {
            *error = TEXT("Missing alternative in a script template");
            return false;
        }
        put(&selected, left);
        put(&selected, choose ? yes : no);
    }
    put(&selected, rest);
    *source = built(&selected);
    return true;
}

static bool quoted(struct builder *out, struct slice value, struct slice *error) {
    return web_emit_value(plan_value_str(value), out, error);
}

bool web_image_binding(struct web_projection *context, const struct bindings_row *binding, uint32_t node,
                       uint32_t value, struct builder *values, struct builder *updates, struct slice guard,
                       struct slice *error) {
    bool media = binding->id == GENERATED_PROP_ID_SRC;
    context->page.live_media |= media;
    context->page.live_images |= !media;
    struct slice attr = binding->id == GENERATED_PROP_ID_POSTER ? TEXT("poster") : TEXT("src");
    put_format(values, "const v{}=", value);
    if (guard.length)
        put_format(values, "{}?", guard);
    put(values, media ? TEXT("$mediaSource(") : TEXT("$imageSource("));
    TRY(web_emit_expr(context, binding->expr, values, error));
    put(values, guard.length ? TEXT("):null;") : TEXT(");"));
    put_format(updates, "if(v{}!=null&&n{}.getAttribute('{}')!==v{})n{}.setAttribute('{}',v{});", value, node,
               attr, value, node, attr, value);
    return true;
}

static bool image_helper(struct web_projection *context, bool head, struct builder *script,
                         struct slice *error) {
    put(script, TEXT("const $headFiles=new Map(["));
    EACH (file, context->assets.urls) {
        put_byte(script, '[');
        TRY(quoted(script, file->key, error));
        put_byte(script, ',');
        TRY(quoted(script, file->value, error));
        put(script, TEXT("],"));
    }
    put(script, TEXT("]);function $assetPath(s){"
                     "const m=/^\\/?(?:\\.\\/)*(assets\\/[^?#]*)([?#].*)?$/.exec(s);"
                     "return m?'/'+($headFiles.get(m[1])??m[1])+(m[2]?? ''):s}"));
    if (context->page.live_media)
        put(script, TEXT("function $mediaSource(s){"
                         "if(typeof s!=='string'||/\\p{Cc}|^ *[/\\\\]{2}/u.test(s)||"
                         "/^ *[^/?#\\\\:]*:/.test(s)&&!/^ *https?:/i.test(s))"
                         "throw Error('media src needs http, https or a relative browser URL');"
                         "return $assetPath(s)}"));
    if (!head && !context->page.live_images)
        return true;
    put(script, TEXT("function $imageSource(s){"
                     "if(typeof s!=='string'||/\\p{Cc}|^ *[/\\\\]{2}/u.test(s)||"
                     "/^ *[^/?#\\\\:]*:/.test(s)&&!/^ "
                     "*(?:(?:symbol|https?):|data:image\\/(?:png|jpeg|webp|gif);base64,)/i.test(s))"
                     "throw Error('imageSource needs http, https or a relative browser URL');"
                     "return $assetPath(s)}"));
    if (!head)
        return true;
    put(script, TEXT("function $headImage(s){s=$imageSource(s);if(!s.startsWith('/assets/'))return s;"));
    struct slice origin = web_public_origin(context);
    if (origin.length) {
        put(script, TEXT("return "));
        TRY(quoted(script, origin, error));
        put(script, TEXT("+s}"));
    } else {
        put(script, TEXT("return document.head.querySelector('meta[property=\"og:image\"]')?.content}"));
    }
    return true;
}

bool web_head_helper(struct web_projection *context, struct builder *script, struct slice *error) {
    if (!context->page.live_head)
        return (!context->page.live_images && !context->page.live_media)
               || image_helper(context, false, script, error);
    struct u32_set fields = context->page.head_fields;
    bool image = u32_set_has(fields, GENERATED_PROP_ID_HEAD_IMAGE);
    bool canonical = u32_set_has(fields, GENERATED_PROP_ID_HEAD_CANONICAL);
    bool robots = u32_set_has(fields, GENERATED_PROP_ID_HEAD_ROBOTS);
    bool extended = image || canonical || robots;
    if (context->page.live_preview || context->page.live_images || context->page.live_media)
        TRY(image_helper(context, context->page.live_preview, script, error));
    if (context->page.live_canonical)
        put(script,
            TEXT("function $headHref(s){if(typeof s!=='string'||/\\p{Cc}|^ *[/\\\\]{2}/u.test(s)||"
                 "/^ *[^/?#\\\\:]*:/.test(s)&&!/^ *(?:https?|mailto|tel):/i.test(s))"
                 "throw Error('href needs http, https, mailto, tel or a relative browser URL');return s}"));
    static const char helper[] = {
#embed "../../../web/src/head.js"
    };
    struct slice body = {helper, sizeof helper};
    TRY(web_script_branch(&body, TEXT("/*split-top{*/"), TEXT("/*}split-top*/"), context->split, error));
    TRY(web_script_branch(&body, TEXT("/*head-tags{*/"), TEXT("/*}head-tags*/"), extended, error));
    struct builder title = {};
    TRY(quoted(&title, context->title, error));
    put(script, TEXT("const $documentHead=(()=>{const r=document;"));
    if (extended) {
        put(script, TEXT("const headTags=["));
        if (u32_set_has(fields, GENERATED_PROP_ID_HEAD_DESCRIPTION))
            put(script, TEXT("['description','meta','name','description','content'],"));
        if (image)
            put(script, TEXT("['image','meta','property','og:image','content'],"));
        if (canonical)
            put(script, TEXT("['canonical','link','rel','canonical','href'],"));
        if (robots)
            put(script, TEXT("['robots','meta','name','robots','content'],"));
        put(script, TEXT("],headKeys=['title',...headTags.map(t=>t[0])];"));
    }
    put(script, slice_replace(body, TEXT("/*head.default*/"), built(&title)));
    put(script, TEXT("return documentHead})();"));
    return true;
}

void web_head_refresh(struct web_projection *context, struct builder *script) {
    if (context->page.live_head)
        put(script, TEXT("$documentHead();"));
}

void web_head_status(struct web_projection *context, struct slice document) {
    uint32_t status;
    if (context->page.status.set && slice_u32(context->page.status.value, &status))
        slice_u32_map_put(&context->head_statuses, document, status);
}

bool web_apply_statuses(struct web_projection *context, struct slice *error) {
    struct slice *table = slice_slice_map_get(context->assets.files, TEXT("routes.json"));
    if (!table || !context->head_statuses.count)
        return true;
    struct json routes;
    TRY(json_parse(*table, &routes, error));
    if (routes.kind != JSON_ARRAY) {
        *error = TEXT("Expected a route table");
        return false;
    }
    bool redirects_only = routes.array.count != 0;
    EACH (row, routes.array)
        if (!json_get(row, TEXT("redirect")))
            redirects_only = false;
    if (redirects_only)
        return true;
    uint32_t *missing = slice_u32_map_get(context->head_statuses, TEXT("404.html"));
    if (missing)
        PUSH(&routes.array,
             OBJECT({TEXT("notfound"), json_bool(true)}, {TEXT("document"), json_text(TEXT("404.html"))},
                    {TEXT("status"), json_u64(*missing)}));
    EACH (row, routes.array) {
        struct json file = json_member(row, TEXT("document"));
        if (file.kind != JSON_STRING || json_get(row, TEXT("redirect")))
            continue;
        const uint32_t *status = slice_u32_map_get(context->head_statuses, file.string);
        if (status)
            json_set(row, TEXT("status"), json_u64(*status));
    }
    *table = json_print(routes);
    context->head_statuses = (struct slice_u32_map){};
    return true;
}
