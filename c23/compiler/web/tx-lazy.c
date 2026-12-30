// web/src/tx_lazy.rs and mutation_host.rs
#include "tx-lazy.h"
#include "action-body.h"
#include "cold-controls.h"
#include "development.h"
#include "emit-expr.h"
#include "account.h"
#include "region-wake.h"
#include "route-slide.h"
#include "../base/command.h"
#include "../base/outside.h"

#define MIN_SHARED_SCRIPT 48000
#define MIN_SHARED_DOCUMENTS 4

bool web_tx_may_share(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (context->regions || context->worlds || context->client_shell || context->snapshot
        || web_slide_enabled(context) || web_account_declared(plan) || plan->resources.count
        || plan->mutations.count || plan->route_guards.count)
        return false;
    if (plan->routes.count >= MIN_SHARED_DOCUMENTS)
        return true;
    EACH (route, plan->routes)
        if (plan_str(plan, route->pages).length)
            return true;
    return false;
}

bool web_shared_guard_views(const struct web_projection *context) {
    return web_development(context) && context->plan->route_guards.count && context->plan->resources.count
           && !context->client_shell && !context->recording->embed && !context->recording->has_fragment;
}

// Request and guarded data documents get their route at startup. Other built
// pages keep the pre-rendered stack and branches in the development activation.
static bool shared_activation(const struct web_projection *context) {
    if (web_shared_guard_views(context))
        return true;
    if (!web_tx_may_share(context))
        return false;
    EACH (route, context->plan->routes)
        if (route->render == RENDER_POLICY_REQUEST)
            return true;
    return false;
}

// Each document records the arm it rendered. Its listeners can share an
// activation whether that arm starts in the document or in the template.
struct slice web_tx_branch(struct web_projection *context, uint32_t id, bool initial) {
    struct web_actions *live = context->actions;
    if (!live->template && web_development(context) && shared_activation(context)) {
        put_format(&live->nodes,
                   "let q{}=r{}.hasAttribute('data-exact-shown');"
                   "const $arm{}=q{}?{}:r{}.content;",
                   id, id, id, id, live->root, id);
        return format("$arm{}", id);
    }
    put_format(&live->nodes, "let q{}={};", id, initial ? TEXT("true") : TEXT("false"));
    return (struct slice){};
}

bool web_inline_activation(struct web_projection *context, struct slice js, struct slice joined,
                           size_t before_drain, struct slice *error) {
    if (context->client_shell && !web_slide_enabled(context)) {
        struct u8_x32 hash = sha256(js);
        struct slice digest = {(const char *)hash.at, sizeof hash.at};
        struct slice file = format("assets/session.{}.js", hex_text(hash.at, 6));
        const struct slice *prior = slice_slice_map_get(context->assets.files, file);
        if (prior && !slice_equal(*prior, js)) {
            *error = format("Publication paths overlap at {}", file);
            return false;
        }
        slice_slice_map_put(&context->assets.files, file, js);
        put_format(&context->page.markup, "<script src=\"/{}\" integrity=\"sha256-{}\"></script>", file,
                   base64_text(digest, BASE64_STANDARD));
        return true;
    }
    if (slice_contains(slice_ascii_lower(js), TEXT("</script"))) {
        *error = TEXT("Unsafe inline script terminator");
        return false;
    }
    if (!joined.length && !context->page.live_readers.count
        && (web_development(context) || js.length >= MIN_SHARED_SCRIPT))
        context->page.activation = js;
    put(&context->page.markup, joined.length ? joined : TEXT("<script>"));
    if (context->page.cold && !context->page.cold->admitted)
        context->page.cold->before_drain = context->page.markup.length + before_drain;
    put(&context->page.markup, js);
    put(&context->page.markup, TEXT("</script>"));
    return true;
}

static bool script_file(struct web_projection *context, struct slice source, struct slice *reference,
                        struct slice *error) {
    struct u8_x32 hash = sha256(source);
    struct slice digest = {(const char *)hash.at, sizeof hash.at};
    struct slice path = format("regions/{}.js", base64_text(digest, BASE64_WEB_BARE));
    const struct slice *prior = slice_slice_map_get(context->assets.files, path);
    if (prior && !slice_equal(*prior, source)) {
        *error = format("Publication paths overlap at {}", path);
        return false;
    }
    if (!prior)
        slice_slice_map_put(&context->assets.files, path, source);
    *reference = format("\"/{}\" integrity=\"sha256-{}\"", path, base64_text(digest, BASE64_STANDARD));
    return true;
}

bool web_tx_document(struct web_projection *context, size_t documents, struct slice file,
                     struct web_activations *entries, struct slice *error) {
    struct slice source = context->page.activation;
    bool development = web_development(context);
    if (!source.length)
        return true;
    if (!development
        && (source.length < MIN_SHARED_SCRIPT || documents < MIN_SHARED_DOCUMENTS
            || !web_tx_may_share(context) || !web_region_can_wait(context)
            || slice_contains(source, TEXT("document.currentScript"))))
        return true;
    // The document supplies the opening stack. Only identical remaining
    // instructions can share a runtime, even across two URLs of the same route.
    struct slice initial = {}, body = source;
    if (context->launch.second.kind == PLAN_VALUE_RECORD && (!development || shared_activation(context))) {
        struct builder value = {};
        TRY(web_emit_value(context->launch.second, &value, error));
        struct slice marker = format("return nav}})({})", built(&value));
        struct slice before, after;
        if (slice_split_once(source, marker, &before, &after)) {
            initial = built(&value);
            struct slice nav =
                development ? TEXT("JSON.parse(document.body.dataset.exactNav)") : TEXT("r._ir");
            body = format("{}return nav}})({}){}", before, nav, after);
        }
    }
    PUSH(entries, {file, source, body, initial});
    return true;
}

// Collect after the document pass. A queued choice or press has a recorder
// and a drain inside the original activation, so it cannot be moved.
bool web_tx_publish(struct web_projection *context, struct web_activations entries, struct slice *error) {
    struct slice_u32_map counts = {};
    EACH (entry, entries) {
        const struct slice *html = slice_slice_map_get(context->assets.files, entry->file);
        struct slice tag = format("<script>{}</script>", entry->script);
        if (!html || !slice_contains(*html, tag))
            continue;
        bool inserted;
        uint32_t *count = slice_u32_map_entry(&counts, entry->body, &inserted);
        *count = inserted ? 1 : *count + 1;
    }
    bool development = web_development(context);
    struct slice recovery = {};
    struct slice_slice_map files = {};
    EACH (entry, entries) {
        const uint32_t *count = slice_u32_map_get(counts, entry->body);
        // Only repeated copies of the same activation count toward the development budget.
        if (!count || *count < 2
            || (development ? entry->body.length <= (128 * 1024 - 1) / (*count - 1)
                            : *count < MIN_SHARED_DOCUMENTS))
            continue;
        struct slice html = *slice_slice_map_get(context->assets.files, entry->file);
        struct slice before, after, head, body;
        if (!slice_split_once(html, format("<script>{}</script>", entry->script), &before, &after)
            || !slice_split_once(before, TEXT("</head>"), &head, &body))
            continue;
        bool inserted;
        struct slice *ref = slice_slice_map_entry(&files, entry->body, &inserted);
        if (development) {
            static const char retry[] = {
#embed "../../../web/src/development-retry.js"
            };
            if (inserted)
                TRY(script_file(context, entry->body, ref, error));
            if (!recovery.length)
                TRY(script_file(context, (struct slice){retry, sizeof retry}, &recovery, error));
            if (entry->initial.length) {
                struct slice tail;
                if (!slice_strip_prefix(body, TEXT("<body"), &tail))
                    continue;
                struct builder attrs = {};
                web_attribute(&attrs, TEXT("data-exact-nav"), entry->initial);
                before = format("{}</head><body{}{}", head, built(&attrs), tail);
            }
            struct slice page =
                format("{}<script src={}></script><script data-exact-retry src={}></script>{}", before, *ref,
                       recovery, after);
            slice_slice_map_put(&context->assets.files, entry->file, page);
            continue;
        }
        if (inserted)
            TRY(script_file(context, web_region_shared(context, entry->body), ref, error));
        struct slice gate = web_region_queue(context, entry->initial);
        struct slice page = format("{}<link rel=\"preload\" as=\"script\" fetchpriority=\"high\" href={}>"
                                   "</head>{}{}<script defer src={}></script>{}",
                                   head, *ref, body, gate, *ref, after);
        slice_slice_map_put(&context->assets.files, entry->file, page);
    }
    return true;
}
