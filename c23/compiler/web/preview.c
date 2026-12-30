// Sandboxed preview frames for standalone documents (LLP 1241).
#include "preview.h"
#include "development.h"
#include "drawing.h"
#include "module-packages.h"
#include "resources.h"
#include "../base/outside.h"
#include "../core-plan/core-plan.h"

static struct slice origin_of(struct slice text) {
    struct web_url url;
    struct slice ignored;
    if (!web_url_parse(text, &url, &ignored) || url.username.length || url.password.some)
        return (struct slice){};
    bool loopback;
    if (url.host_kind == WEB_HOST_DOMAIN) {
        struct slice_list labels = slice_split(url.host, TEXT("."));
        EACH (label, labels) {
            if (!label->length)
                return (struct slice){};
            for (size_t i = 0; i < label->length; i++)
                if (label->at[i] != '-' && !is_ascii_alphanumeric((uint8_t)label->at[i]))
                    return (struct slice){};
        }
        loopback = slice_is(url.host, "localhost");
    } else if (url.host_kind == WEB_HOST_IPV4) {
        loopback = web_url_is_loopback(&url);
    } else {
        return (struct slice){};
    }
    if (!slice_is(url.scheme, "https") && !(loopback && slice_is(url.scheme, "http")))
        return (struct slice){};
    return web_url_origin(&url);
}

static bool refuse(struct json_list *findings, struct slice id, struct slice message,
                   struct slice fix, struct json range, struct slice *error) {
    *error = message;
    struct json empty = json_array((struct json_list){});
    struct json action = OBJECT({TEXT("kind"), json_text(TEXT("command"))},
                                {TEXT("argv"), json_texts(TEXTS(TEXT("exact"), TEXT("--static-web"),
                                      TEXT("build"), TEXT("APP"), TEXT("--out"), TEXT("DIRECTORY")))});
    struct json hint = OBJECT({TEXT("title"), json_text(fix)}, {TEXT("applicability"), json_text(TEXT("none"))},
                              {TEXT("action"), action});
    PUSH(findings, OBJECT({TEXT("id"), json_text(id)}, {TEXT("class"), json_text(TEXT("finding"))},
        {TEXT("severity"), json_text(TEXT("error"))}, {TEXT("message"), json_text(message)},
        {TEXT("range"), range}, {TEXT("lost"), json_text(TEXT("No site is published."))},
        {TEXT("expected"), json_null()}, {TEXT("actual"), json_null()}, {TEXT("related"), empty},
        {TEXT("host_fact"), json_null()}, {TEXT("fixes"), JSON_LIST(hint)},
        {TEXT("doc"), json_text(TEXT("web/REFERENCE.md#refusals"))}, {TEXT("consequences"), empty}));
    return false;
}

static struct slice policy_origins(const struct json *policy, struct slice_set *declared) {
    const struct json *one = json_get(policy, TEXT("origin"));
    const struct json *many = json_get(policy, TEXT("origins"));
    if (one && !many) {
        if (one->kind != JSON_STRING || !one->string.length || !slice_equal(origin_of(one->string), one->string))
            goto invalid;
        slice_set_add(declared, one->string);
    } else if (!one && many && many->kind == JSON_ARRAY && many->array.count) {
        EACH (entry, many->array) {
            if (entry->kind != JSON_STRING || !entry->string.length
                || !slice_equal(origin_of(entry->string), entry->string))
                goto invalid;
            slice_set_add(declared, entry->string);
        }
    } else {
        return TEXT("Set exactly one of web_previews.origin or a nonempty web_previews.origins list.");
    }
    return (struct slice){};
invalid:
    return TEXT("Each web_previews origin must be a canonical HTTPS or loopback HTTP origin without a path.");
}

static struct slice frame(const struct plan *plan, uint32_t site, const struct nodes_row *node,
                          const struct slice_set *declared, struct web_previews *frames,
                          struct slice_set *origins, bool *bound) {
    const struct bindings_row *src = nullptr, *policy = nullptr;
    bool partition = false, message_origins = false, scroll = false;
    EACH (row, sites_node_bindings(plan, node)) {
        if (!src && bindings_row_is_prop(*row, GENERATED_PROP_ID_SRC))
            src = row;
        if (!policy && bindings_row_is_prop(*row, GENERATED_PROP_ID_SANDBOX))
            policy = row;
        partition |= bindings_row_is_prop(*row, GENERATED_PROP_ID_PARTITION);
        message_origins |= bindings_row_is_prop(*row, GENERATED_PROP_ID_MESSAGE_ORIGINS);
        scroll |= bindings_row_is_prop(*row, GENERATED_PROP_ID_SCROLL_LEFT)
                  || bindings_row_is_prop(*row, GENERATED_PROP_ID_SCROLL_TOP);
    }
    if (partition)
        return TEXT("A partitioned browser tab requires a native browser host. Use a sandboxed preview on web.");
    if (message_origins)
        return TEXT("`messageOrigins` works on Android only. Remove it on the web.");
    if (scroll)
        return TEXT("A preview opens at the start of its page. Remove `scrollLeft` and `scrollTop` from the iframe on the web.");
    if (!src)
        return TEXT("A preview needs a src URL.");
    struct slice_option sandbox = policy ? native_tables_literal_string(plan, policy->expr)
                                         : (struct slice_option){};
    if (!sandbox.some)
        return TEXT("A preview needs a literal sandbox policy. Use sandbox=\"\" for a passive document.");
    bool scripts = false, isolated = false;
    struct slice_list tokens = slice_split_ascii_whitespace(sandbox.value);
    EACH (word, tokens) {
        if (slice_is(*word, "allow-scripts"))
            scripts = true;
        else if (slice_is(*word, "allow-same-origin"))
            isolated = true;
        else if (!slice_is(*word, "allow-forms"))
            return TEXT("Preview sandbox tokens may allow scripts, forms and an isolated origin.");
    }
    for (uint32_t i = 0; i < node->handlers.len; i++) {
        switch (plan_handler(plan, node->handlers.start + i)->event) {
        case EVENT_KIND_LOAD:
            break;
        case EVENT_KIND_NAVIGATE:
            return TEXT("Web previews cannot report guest links. Remove `navigate=` from the iframe and use a link in the page.");
        case EVENT_KIND_SCROLL:
            return TEXT("Web previews cannot report where their page is. Remove `scroll=` from the iframe.");
        case EVENT_KIND_MESSAGE:
            if (!scripts || !isolated)
                return TEXT("Preview readiness messages need allow-scripts and allow-same-origin on a separately hosted preview.");
            frames->messages = true;
            break;
        default:
            return TEXT("A preview frame delivers load and message handlers.");
        }
    }
    struct slice_option literal = native_tables_literal_string(plan, src->expr);
    if (literal.some) {
        struct slice origin = origin_of(literal.value);
        if (!origin.length)
            return TEXT("A preview src must be an absolute HTTPS or loopback HTTP URL without credentials.");
        if (declared && !slice_set_has(*declared, origin))
            return TEXT("The preview src must use an origin declared in web_previews.");
        slice_set_add(origins, origin);
    } else {
        *bound = true;
    }
    if (!declared && (!literal.some || isolated))
        return TEXT("Set web_previews.origin or web_previews.origins in app.json for bound URLs and allow-same-origin frames.");
    bool managed = node->handlers.len || !literal.some || isolated;
    if (managed)
        u32_set_add(&frames->managed, site);
    struct dataset_key_option sizing = presentation_dataset_key(
        plan, node, TEXT("exact-frame-sizing"), (struct slice_option){true, TEXT("content-height")});
    if (sizing.some && sizing.value == DATASET_KEY_PRESENT) {
        if (managed)
            u32_set_add(&frames->grid, site);
        else
            frames->passive_fit = true;
    }
    return (struct slice){};
}

static bool head(struct web_projection *context, struct slice_set origins, struct slice *error) {
    struct web_previews *frames = context->previews;
    struct builder out = {};
    struct slice allowed = slice_join((struct slice_list){.at = origins.at, .count = origins.count}, TEXT(" "));
    put_format(&out, "<meta http-equiv=\"Content-Security-Policy\" content=\"frame-src {}\">", allowed);
    if (frames->passive_fit)
        put(&out, TEXT("<style>iframe[data-exact-frame-sizing]{frame-sizing:content-height}</style>"));
    if (frames->managed.count) {
        if (frames->grid.count)
            put(&out, TEXT("<style>exact-preview:where([data-exact-frame-sizing]){display:inline-grid;"
                           "height:max-content;grid:1fr/minmax(0,1fr)!important}"
                           "exact-preview[data-exact-frame-sizing]::part(frame){frame-sizing:content-height;"
                           "height:auto;min-height:0;align-self:stretch}</style>"));
        static const char source[] = {
#embed "../../../web/src/preview.js"
        };
        struct slice code = {source, sizeof source};
        TRY(web_alternative(&code, TEXT("preview.keep"), frames->messages, error));
        code = slice_replace(code, TEXT("/*preview.part*/"),
                             frames->grid.count ? TEXT("element.part.add('frame');") : TEXT(""));
        struct slice warn = TEXT("if (dropped && current()) console.warn(`exact: dropped the oldest ${dropped} "
                                 "of a preview's messages. Exact keeps 32 messages or 64 KiB until the page is ready.`);\n        ");
        code = slice_replace(code, TEXT("/*preview.warn*/"), web_development(context) ? warn : TEXT(""));
        struct slice_slice_map module = {};
        slice_slice_map_put(&module, TEXT(""), code);
        struct slice address = format("exact-preview.{}.mjs", web_modules_digest(module));
        put_format(&out, "<style>:where(exact-preview[data-exact-preview]){{display:inline-block}}</style>"
                         "<script type=\"module\" src=\"/{}\" data-preview-origins=\"{}\"></script>", address, allowed);
        slice_slice_map_put(&context->assets.files, address, code);
    }
    frames->head = built(&out);
    return true;
}

bool web_preview_admit(struct web_projection *context, bool standalone,
                       struct json_list *findings, struct slice *error) {
    const struct json *policy = json_get(&context->manifest->json, TEXT("web_previews"));
    struct slice_set declared = {}, origins = {};
    if (policy) {
        struct slice message = policy_origins(policy, &declared);
        if (message.length) {
            struct json range = json_null();
            if (context->sources && context->sources->manifest_bytes.count)
                range = OBJECT({TEXT("file"), json_text(TEXT("app.json"))}, {TEXT("start"), json_u64(0)},
                               {TEXT("end"), json_u64(context->sources->manifest_bytes.count)},
                               {TEXT("line"), json_u64(1)}, {TEXT("column"), json_u64(1)});
            return refuse(findings, TEXT("web.input-invalid"), message, TEXT("Check web_previews in app.json."),
                          range, error);
        }
    }
    struct web_previews frames = {};
    bool bound = false;
    const struct plan *plan = context->plan;
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_WEB_VIEW)
            continue;
        uint32_t site = (uint32_t)(node - plan->nodes.at);
        struct slice message = standalone ? frame(plan, site, node, policy ? &declared : nullptr,
                                                  &frames, &origins, &bound)
            : TEXT("A preview needs a standalone document to set its frame navigation policy.");
        if (message.length)
            return refuse(findings, TEXT("web.static-required"), message,
                          TEXT("Use an isolated sandboxed preview or open the URL as a link."),
                          web_node_range(context, site), error);
    }
    if (bound)
        EACH (origin, declared)
            slice_set_add(&origins, *origin);
    if (!origins.count)
        return true;
    context->previews = BOX(frames);
    return head(context, origins, error);
}

bool web_preview_grid(const struct web_projection *context, const struct nodes_row *node) {
    return node->node_type == GENERATED_NODE_TYPE_WEB_VIEW && context->previews
           && u32_set_has(context->previews->grid, (uint32_t)(node - context->plan->nodes.at));
}

void web_preview_listener(struct web_projection *context, enum event_kind kind, uint32_t node,
                          struct builder *out) {
    if (kind == EVENT_KIND_MESSAGE)
        put_format(out, "n{}._hears?.();n{}._hears=null;", node, node);
    if (kind == EVENT_KIND_LOAD && context->regions)
        context->page.preview_load = true;
}

// The preview module may mount before the page's shared module arrives. Keep
// each navigation, including consecutive loads of the same host.
void web_preview_early(const struct web_page *page, struct builder *out) {
    if (!page->preview_load)
        return;
    put(out, TEXT("<script>{const s=document.currentScript,r=s.parentNode,q=[],"
                  "save=e=>{if(e.target.matches?.('exact-preview[data-exact-preview]'))q.push(e.target)};"
                  "r.addEventListener('load',save,true);r._previewLoads=()=>{"
                  "r.removeEventListener('load',save,true);r._previewLoads=null;"
                  "for(const n of q)n.dispatchEvent(new Event('load'))};s.remove()}</script>"));
}

void web_preview_replay(const struct web_page *page, struct builder *out) {
    if (page->preview_load)
        put(out, TEXT("document.body._previewLoads?.();"));
}
