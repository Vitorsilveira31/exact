// web/src/output.rs, sanitize.rs, texts.rs and lib.rs
#include "cold-controls.h"
#include "development.h"
#include "tx-lazy.h"
#include "route-loading.h"
#include "guard-opening.h"
#include "route-slide.h"
#include "page-scroll.h"
#include "page-admission.h"
#include "projection.h"
#include "preview.h"
#include "regions.h"
#include "provenance.h"
#include "fragment.h"
#include "game.h"
#include "field-input.h"
#include "field-admission.h"
#include "inert.h"
#include "tab-keys.h"
#include "css-sheet.h"
#include "live-styles.h"
#include "viewport-pointer.h"
#include "tooltip.h"
#include "drawing.h"
#include "markdown.h"
#include "media.h"
#include "choices.h"
#include "declared.h"
#include "snapshot.h"
#include "offline.h"
#include "head.h"
#include "head-policy.h"
#include "publish.h"
#include "closure.h"
#include "embed.h"
#include "app-data.h"
#include "host-sources.h"
#include "modules.h"
#include "app-esm.h"
#include "routes.h"
#include "route-requests.h"
#include "route-split.h"
#include "route-modal.h"
#include "sdui.h"
#include "persistence.h"
#include "account.h"
#include "address-check.h"
#include "agent-manifest.h"
#include "../base/file.h"

// The diagnostic shape includes absent fields for the CLI's JSON readers.
void web_warning(struct json_list *findings, struct slice id, struct slice message, struct slice doc,
                 struct json range) {
    struct json empty = json_array((struct json_list){});
    struct json warning = OBJECT(
        {TEXT("id"), json_text(id)}, {TEXT("class"), json_text(TEXT("finding"))},
        {TEXT("severity"), json_text(TEXT("warning"))}, {TEXT("message"), json_text(message)},
        {TEXT("range"), range}, {TEXT("lost"), json_null()}, {TEXT("expected"), json_null()},
        {TEXT("actual"), json_null()}, {TEXT("related"), empty}, {TEXT("host_fact"), json_null()},
        {TEXT("fixes"), empty}, {TEXT("doc"), json_text(doc)}, {TEXT("consequences"), empty});
    PUSH(findings, warning);
}

void web_refusal(struct json_list *findings, struct slice id, struct slice class, struct slice error,
                 struct slice fix, struct json range, bool private_map) {
    struct json empty = json_array((struct json_list){});
    struct slice_list command = TEXTS(TEXT("exact"), TEXT("--static-web"), TEXT("build"), TEXT("APP"),
                                     TEXT("--out"), TEXT("DIRECTORY"));
    struct slice doc = TEXT("web/REFERENCE.md#refusals");
    if (private_map) {
        fix = TEXT("Keep the JSON report with source maps outside the published directory");
        doc = TEXT("web/REFERENCE.md#private-typescript-source-maps");
        PUSH(&command, TEXT("--map"));
        PUSH(&command, TEXT("--json"));
    }
    struct json action = OBJECT({TEXT("kind"), json_text(TEXT("command"))}, {TEXT("argv"), json_texts(command)});
    struct json hint = OBJECT({TEXT("title"), json_text(fix)}, {TEXT("applicability"), json_text(TEXT("none"))},
                              {TEXT("action"), action});
    struct json host = OBJECT({TEXT("host"), json_text(TEXT("web"))},
                              {TEXT("fact"), json_text(TEXT("This emitter supports static elements, declared URL/resource "
                                                          "snapshots, document links, scalar action parameters, text input "
                                                          "and declared asynchronous list resources."))});
    PUSH(findings, OBJECT({TEXT("id"), json_text(id)}, {TEXT("class"), json_text(class)},
                          {TEXT("severity"), json_text(TEXT("error"))}, {TEXT("message"), json_text(error)},
                          {TEXT("range"), range}, {TEXT("lost"), json_text(TEXT("No site is published."))},
                          {TEXT("expected"), json_null()}, {TEXT("actual"), json_null()},
                          {TEXT("related"), empty}, {TEXT("host_fact"), private_map ? json_null() : host},
                          {TEXT("fixes"), JSON_LIST(hint)}, {TEXT("doc"), json_text(doc)},
                          {TEXT("consequences"), empty}));
}

static void metadata(struct builder *out, struct web_field field, struct slice tag) {
    if (!field.set)
        return;
    put(out, tag);
    web_escape(out, field.value);
    put(out, TEXT("\">"));
}

static uint32_t layout_css(struct builder *out, const struct web_page *page) {
    if (page->headings || page->buttons || page->areas || page->disabled || page->rules
        || page->descriptions || page->markdown_inside || page->markdown_outside) {
        put(out, TEXT("@layer{"));
        if (page->headings)
            put(out, TEXT("[data-exact-layout=h]{margin-block:0}"));
        if (page->buttons)
            put(out, TEXT("[data-exact-layout=b]{box-sizing:content-box}"));
        if (page->areas)
            put(out, TEXT("textarea{font-family:inherit}"));
        if (page->disabled)
            put(out, TEXT("button:disabled{opacity:.45}"));
        if (page->rules)
            put(out, TEXT("[data-exact-layout=r]{width:100%}"));
        if (page->descriptions)
            put(out, TEXT("[data-exact-layout=d]{margin-block:1em}"));
        web_markdown_css(out, page);
        put_byte(out, '}');
    }
    uint32_t rules = out->length;
    web_control_sheet(page, out);
    put(out, built(&page->look_css));
    return rules;
}

static uint32_t page_css(struct builder *out, const struct web_page *page) {
    if (page->root_height)
        put(out, TEXT("html{height:100%;height:100dvh}body{height:100%}"));
    else if (page->joined_height)
        put(out, TEXT("html,body{height:100%}"));
    put(out, page->ground_css);
    uint32_t rules = layout_css(out, page);
    if (page->paired_paint || page->scheme.length) {
        put(out, TEXT("html{color-scheme:"));
        put(out, page->scheme.length ? page->scheme : TEXT("light dark"));
        put_byte(out, '}');
    }
    web_markdown_atoms_css(out, page);
    return rules;
}

static void page_early(struct builder *out, const struct web_page *page) {
    web_preview_early(page, out);
    web_media_recorder(page, out);
    web_field_early(page, out);
    if (page->commands.retain_focus) {
        static const char focus[] = {
#embed "../../../web/src/control/retain-focus.js"
        };
        put(out, TEXT("<script>{const s=document.currentScript,r=s.parentNode;"));
        put(out, (struct slice){focus, sizeof focus});
        put(out, TEXT("s.remove()}</script>"));
    }
}

static struct slice document(const struct web_projection *context, const struct web_page *page,
                             struct slice title, struct slice lang, bool rtl,
                             struct slice app_head, struct slice faces, struct slice offline,
                             struct slice viewport, struct slice preconnect) {
    struct builder out = {};
    put(&out, TEXT("<!doctype html><html"));
    web_attribute(&out, TEXT("lang"), lang);
    if (rtl)
        put(&out, TEXT(" dir=\"rtl\""));
    put(&out, TEXT("><head><meta charset=\"utf-8\"><title>"));
    web_escape(&out, page->title.set ? page->title.value : title);
    put(&out, TEXT("</title><meta name=\"viewport\" content=\"width=device-width,initial-scale=1"));
    put(&out, viewport);
    put(&out, TEXT("\">"));
    if (!slice_contains(app_head, TEXT("<link rel=\"icon\"")))
        put(&out, TEXT("<link rel=\"icon\" href=\"data:,\">"));
    if (context && context->previews)
        put(&out, context->previews->head);
    put(&out, preconnect);
    EACH (href, page->preloads) {
        put(&out, TEXT("<link rel=\"preload\" as=\"image\""));
        web_attribute(&out, TEXT("href"), *href);
        put(&out, TEXT(" fetchpriority=\"high\">"));
    }
    if (slice_contains(built(&page->look_css), TEXT("@layer exact-host{")))
        put(&out, TEXT("<style data-exact-layers>@layer exact-host;</style>"));
    put(&out, TEXT("<style>"));
    put(&out, faces);
    web_page_styles(context, &out);
    if (web_slide_enabled(context))
        web_slide_css(&out);
    uint32_t rules = page_css(&out, page);
    put(&out, TEXT("body{margin:0;font:1rem system-ui,sans-serif}</style>"));
    struct slice sizes = web_pointer_sizes(context);
    if (sizes.length) {
        put(&out, TEXT("<style>"));
        web_escape_style(&out, sizes);
        put(&out, TEXT("</style>"));
    }
    metadata(&out, page->description, TEXT("<meta name=\"description\" content=\""));
    metadata(&out, page->image, TEXT("<meta property=\"og:image\" content=\""));
    metadata(&out, page->canonical, TEXT("<link rel=\"canonical\" href=\""));
    metadata(&out, page->robots, TEXT("<meta name=\"robots\" content=\""));
    put(&out, app_head);
    if (context)
        web_guard_head(context, &out);
    web_scheme_head(&page->commands, &out);
    put(&out, TEXT("</head><body"));
    if (context && context->window_mode)
        web_attribute(&out, TEXT("data-exact-mode"), web_window_words(context, 0));
    struct slice markup = built(&page->markup);
    if (app_head.length && !slice_contains(markup, TEXT(" id=\"exact-root\"")))
        web_attribute(&out, TEXT("id"), TEXT("exact-root"));
    put_byte(&out, '>');
    web_cold_measure(page, built(&out), offline);
    page_early(&out, page);
    if (context)
        web_css_offsets(context->sheet, rules, out.length);
    if (page->cold && page->cold->large && page->cold->before_drain < markup.length) {
        put(&out, slice_range(markup, 0, page->cold->before_drain));
        web_cold_drain(page, false, &out);
        put(&out, slice_range(markup, page->cold->before_drain, markup.length));
    } else
        put(&out, markup);
    web_page_script(context, &out);
    put(&out, offline);
    put(&out, TEXT("</body></html>"));
    return built(&out);
}

// A literal request route shares the plan's query parameters even if only a sibling reads them.
static bool request_literal(const struct web_projection *context, struct slice url) {
    const struct plan *plan = context->plan;
    if (!plan->query_params.count || context->client_shell)
        return false;
    EACH (route, plan->routes)
        if (route->render == RENDER_POLICY_REQUEST && slice_equal(plan_str(plan, route->pattern), url))
            return true;
    return false;
}

static bool documents(const struct plan *plan, const struct source_map *map, const struct manifest *manifest,
                      const struct sources_sources *sources, struct slice directory,
                      struct web_build *build, struct slice *error) {
    if (!manifest || !manifest->declared) {
        build->environment_error = true;
        *error = TEXT("Cannot read app.json");
        web_refusal(&build->findings, TEXT("web.environment"), TEXT("environment"), *error,
                    TEXT("Provide the app manifest with its name"), json_null(), false);
        return false;
    }
    struct json name = json_member(&manifest->json, TEXT("name"));
    struct slice title = name.kind == JSON_STRING && name.string.length ? name.string : manifest->name;
    const struct json *lang = json_get(&manifest->json, TEXT("lang"));
    if (lang && (lang->kind != JSON_STRING || !lang->string.length)) {
        *error = TEXT("Set lang to a nonempty document language in app.json");
        return false;
    }
    struct json host = json_member(&manifest->json, TEXT("host"));
    const struct json *web = json_get(&host, TEXT("web"));
    const struct json *head = web ? json_get(web, TEXT("head")) : nullptr;
    const struct json *offline = web ? json_get(web, TEXT("offline")) : nullptr;
    const struct json *csp = web ? json_get(web, TEXT("csp")) : nullptr;
    if (web && json_get(web, TEXT("cspReportOnly"))) {
        *error = TEXT("In host.web.csp, the web build takes a list of origins per directive.");
        return false;
    }
    if (web && (web->kind != JSON_OBJECT
                || web->object.count > (size_t)(head != nullptr) + (size_t)(offline != nullptr)
                                           + (size_t)(csp != nullptr))) {
        *error = TEXT("Use the full web publisher for manifest web options");
        return false;
    }
    struct web_offline config = {};
    struct web_tooltips tooltips;
    TRY(web_tooltip_options(&manifest->json, &tooltips, error));
    TRY(web_settings_validate(manifest, plan, error));
    if (!web_input_types(plan, error)) {
        web_refusal(&build->findings, TEXT("web.input-invalid"), TEXT("finding"), *error,
                    TEXT("Use a constant type or choose between \"text\" and \"password\""), json_null(), false);
        return false;
    }
    bool embed = build->recording && build->recording->embed;
    bool fragment = build->recording && build->recording->has_fragment;
    TRY(web_offline_prepare(embed || fragment ? nullptr : offline, &config, error));
    config.directory = directory;
    const struct locales_row *base = plan->locales.count ? plan->locales.at : nullptr;
    struct slice declared = lang ? lang->string : TEXT("en");
    struct slice language = !lang && base ? plan_str(plan, base->name) : declared;
    const struct sites *sites = map ? map->sites : nullptr;
    struct web_projection context = {.plan = plan, .sites = sites, .manifest = manifest, .sources = sources,
                                     .directory = directory, .recording = build->recording};
    if (map && !fragment && !embed)
        context.declared_modals = map->declared_modals;
    TRY(web_preview_admit(&context, !fragment && !embed, &build->findings, error));
    TRY(web_account_prepare(&context, error));
    const struct plan *recorded_plan = context.plan;
    if (fragment || embed)
        TRY(web_mount_admit(&context, error));
    web_closure_begin(&context);
    plan = context.plan;
    context.title = title;
    struct json scheme = json_member(&manifest->json, TEXT("userInterfaceStyle"));
    struct slice_slice_pair_list pages = {};
    struct web_entries entries = {};
    TRY(web_declarations(&context, &entries, error));
    TRY(web_stream_routes(&context, map, &build->findings, error));
    if (fragment || embed) {
        // Only a standalone publication can defer a view to another entry document.
        context.separate = (struct slice_list){};
        context.cold_heads = false;
        context.client_shell = false;
    }
    TRY(web_literal_documents(&context, &pages, error));
    TRY(web_snapshot_read(&context, &pages, error));
    if (embed) {
        pages = (struct slice_slice_pair_list){};
        PUSH(&pages, {TEXT("/"), TEXT("index.js")});
    } else {
        TRY(web_entries_begin(&context, &entries, pages, error));
        if (!pages.count)
            TRY(web_entries_expand(&context, &entries, &pages, true, error));
    }
    struct slice app_head = {}, faces = {}, viewport = {};
    if (!fragment && !web_viewport_meta(&context, &viewport, error)) {
        web_refusal(&build->findings, TEXT("web.static-required"), TEXT("finding"), *error,
                    TEXT("Use one constant fit. If the root's fit reads state or a resource, set web_viewport_fit"),
                    json_null(), false);
        return false;
    }
    if (!fragment && !embed)
        TRY(web_app_head(&context, &app_head, &build->findings, error));
    TRY(web_asset_literals(&context, error));
    TRY(web_modules_prepare(&context, error));
    TRY(web_esm_prepare(&context, error));
    TRY(web_font_faces(&context, &faces, error));
    TRY(web_theme_prepare(&context, error));
    if (context.theme_css.length)
        faces = format("{}{}", faces, context.theme_css);
    // Stateful links can move between visits even when no handler writes the router.
    bool session = web_route_session(&context);
    context.route_history = plan->router.some && (embed || web_route_writes(plan) || session);
    if (!fragment && !embed) {
        TRY(web_markdown_documents(&context, error));
        web_regions_prepare(&context, pages, map && map->wrote_notfound);
        web_css_begin(&context);
    }
    TRY(web_page_admit(&context, &faces, error));
    web_inert_prepare(&context);
    web_tab_prepare(&context);
    struct web_activations activations = {};
    struct web_requests requests = web_requests_prepare(&context, session && !embed);
    for (size_t i = 0; i < pages.count; i++) {
        const struct slice_slice_pair *route = &pages.at[i];
        web_css_page(context.sheet, route->second);
        context.page = (struct web_page){.paired_paint = context.theme_paired};
        TRY(web_provenance_page(&context, map, route->first, error));
        if (scheme.kind == JSON_STRING && slice_in(scheme.string, "light", "dark"))
            context.page.scheme = scheme.string;
        TRY(web_launch(&context, route->first, error));
        web_regions_launch(&context, route->second);
        TRY(web_snapshot_settle(&context, error));
        if ((build->recording || context.separate.count) && !fragment && !embed && !web_development(&context))
            web_route_report_begin(&context, route->first, route->second);
        struct theme_batch_guard_option guard = theme_batch_enter(plan);
        bool projected = web_project(&context, &requests, error);
        if (guard.some)
            theme_batch_guard_drop(&guard.value);
        if (!projected)
            return false;
        web_closure_page(&context);
        if (build->recording && map)
            web_field_needs(&context, map, route->second, build);
        TRY(web_tooltip_publish(&context, &tooltips, error));
        struct slice preconnect = context.early && !context.page.static_routes
                                      ? context.early->preconnect : (struct slice){};
        struct slice html;
        if (fragment || embed) {
            struct builder layout = {};
            struct builder markup = {};
            page_early(&markup, &context.page);
            put(&markup, built(&context.page.markup));
            if (embed) {
                put(&layout, faces);
                page_css(&layout, &context.page);
                put(&layout, web_pointer_sizes(&context));
                TRY(web_bundle_module(&context, built(&layout), built(&markup), &html, error));
            } else {
                layout_css(&layout, &context.page);
                web_markdown_atoms_css(&layout, &context.page);
                TRY(web_fragment_document(&context, built(&layout), built(&markup), &html, error));
            }
        } else {
            TRY(web_tx_document(&context, pages.count, route->second, &activations, error));
            struct slice initial = context.page.commands.locale && base ? plan_str(plan, base->name) : language;
            html = document(&context, &context.page, title, initial, base && base->rtl, app_head, faces,
                            config.start, viewport, preconnect);
        }
        web_route_report_end(&context, app_head);
        if (!fragment && !embed)
            web_cold_report(&context, map, route->second, build);
        slice_slice_map_put(&context.assets.files, route->second, html);
        if (embed)
            continue;
        if (!context.snapshot && !context.page.interactive && !plan->resources.count && !plan->mutations.count
            && !slice_contains(route->first, TEXT("?"))
            && (context.page.reads_query || request_literal(&context, route->first)))
            slice_set_add(&entries.query_shells, route->first);
        if (context.page.uses_wasm)
            slice_set_add(&context.wasm_documents, route->second);
        web_head_status(&context, route->second);
        TRY(web_entries_expand(&context, &entries, &pages, i + 1 == pages.count, error));
    }
    TRY(web_split_check(&context, error));
    web_css_finish(&context);
    TRY(web_tx_publish(&context, activations, error));
    if (!embed && !slice_slice_map_has(context.assets.files, TEXT("404.html"))) {
        struct web_page missing = {};
        put(&missing.markup, TEXT("<h1>Not found</h1>"));
        struct slice fallback_head =
            head && head->kind == JSON_ARRAY && head->array.count ? app_head : (struct slice){};
        struct slice fallback =
            document(nullptr, &missing, TEXT("Not found"), declared, false, fallback_head, (struct slice){},
                     config.start, (struct slice){}, (struct slice){});
        slice_slice_map_put(&context.assets.files, TEXT("404.html"), fallback);
    }
    if (!embed)
        TRY(web_entry_rows(&context, &entries, &pages, error));
    TRY(web_account_publish(&context, error));
    TRY(web_apply_statuses(&context, error));
    TRY(web_document_assets(&context.assets, pages, error));
    if (!fragment)
        TRY(web_sdui_attach(&context, pages, error));
    if (!fragment && build->recording && build->recording->agent_manifest)
        TRY(web_agent_manifest(plan, &context.assets, error));
    if (build->game)
        TRY(web_game(&context, error));
    build->local_workers = context.local_workers;
    TRY(web_regions_publish(&context, error));
    if (build->recording) {
        build->recording->assets = BOX(context.assets.fingerprints);
        build->recording->enumerated_urls = entries.enumerated;
        web_closure_finish(&context);
        if (map && sources) {
            const struct plan *projected = context.plan;
            if (fragment || embed)
                context.plan = recorded_plan;
            TRY(web_record_inputs(&context, map, error));
            context.plan = projected;
        }
        TRY(web_provenance_publish(&context, error));
    }
    TRY(web_offline_finish(&context.assets, &config, error));
    if (!embed)
        TRY(web_head_policies(&context, pages, build, error));
    TRY(web_regions_finish(&context, build, error));
    TRY(web_check_external_files(&context, error));
    TRY(web_assets_check(&context, error));
    TRY(web_route_reports_finish(&context, map && map->wrote_notfound, build, error));
    web_readonly_notes(&context, map, build);
    web_drawing_notes(&context, &build->findings);
    web_route_modal_notes(&context, &build->findings);
    build->files = context.assets.files;
    build->statuses = context.head_statuses;
    return true;
}

bool web_static_documents(const struct plan *plan, const struct manifest *manifest,
                          struct slice_slice_map *files, struct slice *error) {
    struct web_build build = {};
    TRY(web_address_check(plan, nullptr, (struct slice){}, &build, error));
    TRY(documents(plan, nullptr, manifest, nullptr, (struct slice){}, &build, error));
    *files = build.files;
    return true;
}

bool web_compile_static(struct slice contract, struct slice_slice_map *files, struct slice *error) {
    struct web_build build = {};
    TRY(web_compile_site(contract, &build, error));
    *files = build.files;
    return true;
}

struct publication_input {
    struct slice path;
    struct web_build *build;
};

static void layout_warnings(struct publication_input input, struct compile_error_list warnings) {
    struct slice_list *messages = &input.build->layout_warnings;
    struct slice_option name = path_file_name(input.path);
    uint32_t other = 0;
    EACH (warning, warnings) {
        if (slice_is(warning->id, "lower-width-padding")) {
            PUSH(messages, format("{}:{}:{}: [{}] {}", name.some ? name.value : input.path,
                                  warning->span.line, warning->span.col, warning->id, warning->message));
        } else
            other++;
    }
    if (other)
        PUSH(messages, format("run `exact check web` to read {} compiler warning{}", other,
                              other == 1 ? TEXT("") : TEXT("s")));
}

static bool publication(void *raw, struct compile_cx *cx, struct port_compiled *out,
                        struct compile_error_list *errors) {
    struct publication_input input = *(struct publication_input *)raw;
    bool development = input.build && input.build->recording && input.build->recording->development;
    struct capture_sites capture = {.kind = CAPTURE_SITES_PUBLICATION, .publication.omissions = development};
    struct lowered_plan_source_map_option_pair compiled = {};
    struct compile_error_list warnings = {};
    TRY(lowered_compile_publication_in(cx, input.path, (struct slice_option){}, capture, false, cx->page_target,
                                       input.build ? &warnings : nullptr, (struct captured_manifest_option){},
                                       &compiled, errors));
    if (compiled.first.kind != LOWERED_PLAN_ORDINARY || !compiled.second.some)
        UNREACHABLE("Web publication requests a mapped plan without a collection port");
    out->kind = PORT_COMPILED_ORDINARY;
    out->ordinary.first = compiled.first.ordinary;
    out->ordinary.second = compiled.second.value;
    TRY(source_map_check_host_support(&out->ordinary.second, TEXT("web"), &out->ordinary.first, errors));
    if (input.build)
        layout_warnings(input, warnings);
    return true;
}

static struct json diagnostic_range(const struct compile_error *diagnostic, struct slice contract) {
    struct slice file = diagnostic->file.some ? diagnostic->file.value : contract;
    struct slice_option parent = path_parent(contract);
    struct slice name = file;
    if (parent.some) {
        struct slice_option stripped = path_strip_prefix(file, parent.value);
        if (stripped.some)
            name = stripped.value;
        else {
            struct slice canonical = {};
            if (path_canonical(file, &canonical, nullptr)) {
                struct slice_option again = path_strip_prefix(canonical, parent.value);
                if (again.some)
                    name = again.value;
            }
        }
    }
    struct slice text = {};
    if (!file_read_text(file, &text, nullptr) || diagnostic->span.line == 0)
        return json_null();
    struct size_size_pair_option range = edits_span_byte_range(text, diagnostic->span);
    if (!range.some)
        return json_null();
    uint32_t line_start = range.value.first;
    while (line_start > 0 && text.at[line_start - 1] != '\n')
        line_start--;
    uint32_t column = 1;
    for (uint32_t at = line_start; at < range.value.first && at < text.length;) {
        next_code_point(text, &at);
        column++;
    }
    return OBJECT({TEXT("file"), json_text(name)},
                  {TEXT("start"), json_u64(range.value.first)},
                  {TEXT("end"), json_u64(range.value.second)},
                  {TEXT("line"), json_u64(diagnostic->span.line)},
                  {TEXT("column"), json_u64(column)});
}

static void app_refusal(struct json_list *findings, const struct compile_error *diagnostic, struct slice contract) {
    struct slice file = diagnostic->file.some ? diagnostic->file.value : contract;
    struct slice_option parent = path_parent(contract);
    struct slice_option name = parent.some ? path_strip_prefix(file, parent.value) : (struct slice_option){};
    struct slice text = {};
    if (!file_read_text(file, &text, nullptr))
        text = (struct slice){};
    struct json range = OBJECT({TEXT("file"), json_text(name.some ? name.value : file)},
                               {TEXT("start"), json_u64(0)}, {TEXT("end"), json_u64(text.length)},
                               {TEXT("line"), json_u64(1)}, {TEXT("column"), json_u64(1)});
    struct slice pointer, fix;
    bool located = slice_starts(diagnostic->message, TEXT("/"))
                   && slice_split_once(diagnostic->message, TEXT(": "), &pointer, &fix);
    web_refusal(findings, diagnostic->id, TEXT("finding"), diagnostic->message,
                located ? fix : diagnostic->message, range, false);
    if (located)
        json_set(&findings->at[findings->count - 1], TEXT("actual"), json_text(pointer));
}

static bool compile_publication(struct slice contract, struct port_compiled *compiled, struct slice *directory,
                                struct web_build *build, struct slice *error) {
    struct compile_session fresh = compile_session_for_target((struct slice_option){true, TEXT("web")});
    struct compile_session *session = build && build->check_session ? build->check_session : &fresh;
    struct compile_error_list errors = {};
    struct publication_input input = {contract, build};
    if (!compile_session_with_cx_port_compiled_compile_error_list_result(
            session, publication, &input, compiled, &errors)
        || !driver_app_root(contract, directory, &errors)) {
        struct builder messages = {};
        EACH (diagnostic, errors) {
            if (build && slice_is(diagnostic->pass, "app") && !slice_is(diagnostic->id, "app-auth-required"))
                app_refusal(&build->findings, diagnostic, contract);
            else if (build && slice_in(diagnostic->id, "contract-module-target-unsupported",
                                  "manifest-grant-missing", "manifest-grant-scope-owed"))
                web_refusal(&build->findings, diagnostic->id, TEXT("finding"), diagnostic->message,
                            diagnostic->message, json_null(), false);
            else if (build)
                web_refusal(&build->findings, TEXT("web.input-invalid"), TEXT("finding"),
                            diagnostic->message,
                            TEXT("Repair the Contract source at the compiler's range"),
                            diagnostic_range(diagnostic, contract), false);
            if (messages.length)
                put_byte(&messages, '\n');
            put_format(&messages, "{}: {}", diagnostic->id, diagnostic->message);
        }
        *error = built(&messages);
        return false;
    }
    return true;
}

bool web_compile_publication(struct slice contract, struct port_compiled *compiled, struct slice *directory,
                             struct slice *error) {
    return compile_publication(contract, compiled, directory, nullptr, error);
}

// A data bake can stamp a device sample on a host resource. The browser
// answers the original declaration when it activates each document.
static bool specialize(struct plan *plan, const struct source_map *map, const struct manifest *manifest,
                       struct slice directory, struct web_build *build, struct slice *error) {
    struct resources_row_list rows = plan->resources;
    struct u32_u32_map declarations = {};
    for (uint32_t i = 0; i < rows.count; ++i)
        if (web_host_source(plan_str(plan, rows.at[i].source)))
            u32_u32_map_put(&declarations, rows.at[i].name.value, i);
    TRY(web_specialize_data(plan, map, manifest, directory, build, error));
    for (uint32_t i = 0; i < plan->resources.count; ++i) {
        struct resources_row *row = &plan->resources.at[i];
        const uint32_t *prior = u32_u32_map_get(declarations, row->name.value);
        if (prior) {
            row->initial = rows.at[*prior].initial;
            row->initial_args = rows.at[*prior].initial_args;
            row->reader = rows.at[*prior].reader;
        }
    }
    return true;
}

bool web_compile_site(struct slice contract, struct web_build *build, struct slice *error) {
    if (build->recording && build->recording->app_source_maps)
        build->recording->source_maps = json_object();
    struct port_compiled compiled = {};
    struct slice directory;
    TRY(compile_publication(contract, &compiled, &directory, build, error));
    if (!compiled.ordinary.second.event_streams.ok) {
        *error = compiled.ordinary.second.event_streams.error;
        return false;
    }
    const struct sources_sources *sources = compiled.ordinary.second.sources;
    const struct manifest *manifest = sources && sources->manifest.some ? &sources->manifest.value : nullptr;
    TRY(web_address_check(&compiled.ordinary.first, &compiled.ordinary.second, directory, build, error));
    struct web_projection readers = {.plan = &compiled.ordinary.first, .sites = compiled.ordinary.second.sites,
                                     .sources = sources, .manifest = manifest, .directory = directory,
                                     .recording = build->recording};
    struct web_markdown_rows rows = {};
    TRY(web_markdown_inspect(&readers, &rows, &build->findings, error));
    TRY(specialize(&compiled.ordinary.first, &compiled.ordinary.second, manifest, directory, build, error));
    TRY(web_markdown_answers(&readers, rows, &build->findings, error));
    TRY(documents(&compiled.ordinary.first, &compiled.ordinary.second, manifest, sources, directory, build, error));
    return true;
}
