// cli/src/ops/check.rs
#include "check.h"
#include "check-mobile.h"
#include "check-diagnostics.h"
#include "check-hosts.h"
#include "queries.h"
#include "../apple/apple.h"
#include "../driver/check-target.h"
#include "../lower/lower.h"
#include "../web/decorations.h"
#include "../web/cli.h"
#include "../macos/macos.h"
#include <stdio.h>

struct check_options {
    struct slice_list argv;
    struct slice host, entry, stdin_as;
    bool json, strict, input;
};

static bool linux_delivery_command(void *context, struct slice name, uint64_t argc) {
    (void)context;
    (void)argc;
    return slice_in(name, "deliveryActivate", "deliveryCheck");
}

static bool linux_activity_send_instruction(void *context, struct bytecode_instruction instruction) {
    const struct plan *plan = context;
    return instruction.op == OPCODE_SEND
           && slice_in(plan_str(plan, (struct str_id){(uint32_t)instruction.args.at[1]}),
                       "startActivity", "updateActivity", "endActivity");
}

static bool linux_activity_provider_selected(const struct plan *plan, const struct json *manifest) {
    struct json host = json_member(manifest, TEXT("host"));
    struct json linux = json_member(&host, TEXT("linux"));
    EACH (module, plan->modules)
        if (slice_equal(local_provider_interface(plan_str(plan, module->package)), NOTIFICATIONS))
            return false;
    return json_member(&linux, TEXT("drawing")).kind != JSON_NULL
           || code_any_instruction(plan, linux_activity_send_instruction, (void *)plan);
}

static bool macos_launches_documents(const struct json *manifest) {
    struct json launch = json_member(manifest, TEXT("launch_handler"));
    struct json mode = json_member(&launch, TEXT("client_mode"));
    struct json_list values = mode.kind == JSON_ARRAY ? mode.array : (struct json_list){&mode, 1, 0};
    EACH (item, values)
        if (item->kind == JSON_STRING) {
            if (slice_is(item->string, "navigate-new"))
                return true;
            if (slice_in(item->string, "auto", "navigate-existing", "focus-existing"))
                return false;
        }
    return false;
}

static bool macos_account_page_zoom_command(void *context, struct slice name, uint64_t argc) {
    (void)context;
    (void)argc;
    return slice_is(name, "setPageZoom");
}

static bool macos_account_open_window_command(void *context, struct slice name, uint64_t argc) {
    (void)context;
    (void)argc;
    return slice_is(name, "openWindow");
}

static bool macos_account_style_reads_viewport(void *context, uint16_t id, struct plan_code code,
                                                struct slice text) {
    (void)context;
    (void)id;
    (void)code;
    return env_reads_local_region(text) || inset_readers_reads_local_safe_area(text)
           || inset_readers_reads_window_safe_area(text) || env_reads_window_insets(text);
}

static bool macos_account_geometry_wants(const struct plan *plan, struct slice group, struct slice name) {
    EACH (resource, plan->resources)
        if (geometry_wants(plan, resource, group, name))
            return true;
    return false;
}

// Mirrors appkit_viewport, appkit_window_insets and SelectedPlan::viewport in host/macos.
static bool plan_reads_viewport(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_VIEWPORT_FIT)
           || geometry_reads_resource(plan, TEXT("exactGeometry"), TEXTS(TEXT("observations")))
           || geometry_reads_resource(plan, TEXT("exactViewport"),
                                      TEXTS(TEXT("safeAreaTop"), TEXT("safeAreaRight"),
                                            TEXT("safeAreaBottom"), TEXT("safeAreaLeft"),
                                            TEXT("screenReader"), TEXT("displayMode"),
                                            TEXT("fullscreen"), TEXT("prefersColorScheme"),
                                            TEXT("prefersReducedMotion"),
                                            TEXT("prefersReducedTransparency"),
                                            TEXT("prefersContrast"),
                                            TEXT("differentiateWithoutColor"),
                                            TEXT("showBorders")))
           || geometry_hierarchy(plan)
           || macos_account_geometry_wants(plan, TEXT("chrome"), TEXT("auxiliaryTopLeftArea"))
           || macos_account_geometry_wants(plan, TEXT("chrome"), TEXT("auxiliaryTopRightArea"))
           || inset_readers_style_reads(plan, macos_account_style_reads_viewport, nullptr)
           || queries_any_command(plan, macos_account_page_zoom_command, nullptr);
}

static bool manifest_has_rust_drawing(const struct json *manifest) {
    struct json worlds = json_member(manifest, TEXT("worlds"));
    struct json surfaces = json_member(manifest, TEXT("surfaces"));
    return (worlds.kind == JSON_OBJECT && worlds.object.count)
           || (surfaces.kind == JSON_OBJECT && surfaces.object.count);
}

static bool plan_uses_custom_fonts(const struct plan *plan) {
    return plan->faces.count || plan->families.count || plan->stacks.count > 8;
}

static bool plan_uses_account_native_events(const struct plan *plan) {
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_HOVER)
            return true;
    return false;
}

static bool plan_uses_account_menu_commands(const struct plan *plan) {
    EACH (binding, plan->bindings) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_MENU_PLACEMENT))
            continue;
        struct slice_option literal = native_tables_literal_string(plan, binding->expr);
        if (!literal.some)
            return true;
        EACH (word, slice_split_whitespace(literal.value))
            if (!slice_in(*word, "none", "dock", "status", "selection", "only", "search", "separator"))
                return true;
    }
    return false;
}

// Mirrors navigation_chrome in apple/tool/src/selection/bars.rs.
static bool plan_uses_account_navigation_chrome(const struct plan *plan) {
    if (!plan->router.some)
        return false;
    if (core_plan_binds_property(plan, GENERATED_PROP_ID_NAVIGATION_BAR)
        || core_plan_binds_property(plan, GENERATED_PROP_ID_NAVIGATION_SCROLL)
        || core_plan_binds_property(plan, GENERATED_PROP_ID_VIEWPORT_FIT))
        return true;
    EACH (entry, native_tables_listeners(plan, EVENT_KIND_NAVIGATE))
        if (entry->second.node_type != GENERATED_NODE_TYPE_WEB_VIEW)
            return true;
    return false;
}

// Mirrors window_links, plan_uses_window_links and plan_uses_named_windows in
// engine/core-plan/src/native_tables.rs.
static bool macos_account_window_target(struct slice target) {
    return native_tables_new_window_target(target) || native_tables_appkit_window_name(target);
}

static bool plan_uses_account_window_links(const struct plan *plan) {
    EACH (node, plan->nodes) {
        bool internal = false;
        struct bool_option target = {};
        bool settings = false;
        EACH (binding, sites_node_bindings(plan, node)) {
            if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_HREF)) {
                struct slice_option href = native_tables_literal_string(plan, binding->expr);
                internal = !href.some
                           || (slice_starts(href.value, TEXT("/"))
                               && !slice_starts(href.value, TEXT("//")));
            } else if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_TARGET)) {
                struct slice_option name = native_tables_literal_string(plan, binding->expr);
                target = (struct bool_option){true, !name.some || macos_account_window_target(name.value)};
            } else if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS)) {
                struct slice_option keys = native_tables_literal_string(plan, binding->expr);
                settings = !keys.some || native_tables_appkit_settings_shortcut(keys.value);
            }
        }
        if (internal && (target.some ? target.value : settings))
            return true;
    }
    return false;
}

static bool plan_uses_account_multiple_windows(const struct plan *plan) {
    return plan->route_windows.count
           || queries_any_command(plan, macos_account_open_window_command, nullptr)
           || plan_uses_account_window_links(plan);
}

static bool plan_reads_account_window_name(const struct plan *plan) {
    EACH (resource, plan->resources) {
        if (!slice_is(plan_str(plan, resource->source), "exactPage"))
            continue;
        const struct types_row *type = plan_type(plan, resource->ty);
        for (uint32_t i = 0; i < type->fields.len; i++)
            if (slice_is(plan_str(plan, plan_field(plan, type->fields.start + i)->name), "name"))
                return true;
    }
    return false;
}

static bool plan_uses_account_named_multiple_windows(const struct plan *plan) {
    return plan_uses_account_multiple_windows(plan) && plan_reads_account_window_name(plan);
}

// Mirrors SelectedPlan::menus and selection::menu_commands in host/macos/src/select.rs
// and apple/tool/src/selection.rs.
static bool plan_requires_account_menus(const struct plan *plan) {
    if (core_plan_binds_property(plan, GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS)
        || core_plan_binds_property(plan, GENERATED_PROP_ID_MENU_REMOVE)
        || core_plan_binds_property(plan, GENERATED_PROP_ID_MENU_KEYS)
        || plan_uses_account_menu_commands(plan))
        return true;
    EACH (binding, plan->bindings)
        if (native_tables_binding_uses_menu_placement(plan, *binding, TEXT("dock"))
            || native_tables_binding_uses_menu_placement(plan, *binding, TEXT("status"))
            || native_tables_binding_uses_menu_placement(plan, *binding, TEXT("search")))
            return true;
    return false;
}

static bool macos_account_host_command(void *context, struct slice name, uint64_t argc) {
    (void)context;
    return slice_is(name, "openURL") || slice_is(name, "share") || slice_is(name, "close") && argc == 0
           || slice_is(name, "saveFile.text") || slice_is(name, "setScheme")
           || core_plan_appkit_command(name)
           || slice_in(name, "focus", "blur", "selectText", "setRangeText", "format")
           || slice_is(name, "setSelectionRange") && argc == 3
           || slice_is(name, "requestFullscreen") && argc == 0
           || slice_is(name, "scrollIntoView") && (argc == 4 || argc == 7)
           || slice_is(name, "scrollBy") && argc == 3;
}

static bool plan_uses_account_host_commands(const struct plan *plan) {
    if (queries_any_command(plan, macos_account_host_command, nullptr))
        return true;
    for (uint32_t i = 0; i < plan->types.count; i++)
        if (plan_is_text_range(plan, i))
            return true;
    EACH (node, plan->nodes)
        if (lists_selection(plan, node).some)
            return true;
    return false;
}

static struct json range_for(struct slice_slice_map files, struct slice file, struct syntax_span span) {
    const struct slice *text = slice_slice_map_get(files, file);
    if (!span.line || !text)
        return json_null();
    struct size_size_pair_option bytes = edits_span_byte_range(*text, span);
    if (!bytes.some)
        return json_null();
    file = check_display_path(file);
    size_t start = bytes.value.first;
    uint32_t column = 1;
    for (size_t i = start; i && text->at[i - 1] != '\n'; i--)
        column += slice_is_boundary(*text, i - 1);
    return OBJECT({TEXT("file"), json_text(file)}, {TEXT("start"), json_u64(start)},
                  {TEXT("end"), json_u64(bytes.value.second)}, {TEXT("line"), json_u64(span.line)},
                  {TEXT("column"), json_u64(column)});
}

static struct json finding(const struct compile_error *error, const struct check_report *report) {
    struct slice file = error->file.some ? error->file.value : report->file;
    struct json_list related = {};
    EACH (site, error->related) {
        struct slice path = site->file.some ? site->file.value : file;
        struct json range = range_for(report->files, path, site->span);
        if (range.kind != JSON_NULL)
            PUSH(&related, OBJECT({TEXT("range"), range}, {TEXT("note"), json_text(site->note)}));
    }
    struct slice message = error->message;
    struct json actual = json_null(), expected = json_null(), empty = json_array((struct json_list){});
    struct json fixes = empty;
    bool module = slice_is(error->pass, "module-warning");
    if (module || slice_is(error->pass, "mobile-warning")) {
        if (error->id.length)
            actual = json_text(error->id);
        if (module) {
            struct json action = OBJECT({TEXT("kind"), json_text(TEXT("command"))},
                                        {TEXT("argv"), json_texts(TEXTS(TEXT("exact"), TEXT("dev"), TEXT("ios")))});
            struct json fix = OBJECT(
                {TEXT("title"), json_text(TEXT("On a Mac, a CLI built from an Exact checkout links this app whole and opens it"))},
                {TEXT("applicability"), json_text(TEXT("none"))}, {TEXT("action"), action});
            fixes = json_array(LIST_OF(struct json_list, fix));
        }
    } else if (slice_in(error->pass, "admission", "admission-note")) {
        struct slice hint = slice_is(error->pass, "admission") ? check_mobile_hint(error->id) : message;
        actual = json_text(error->id);
        if (hint.length)
            expected = json_text(hint);
    } else if (error->id.length) {
        struct slice code = format("[{}]", error->id);
        actual = json_text(code);
        message = format("{} {}", code, message);
    }
    bool warning = module || slice_in(error->pass, "warning", "mobile-warning");
    struct slice id = warning ? TEXT("check.warning") : TEXT("check.finding");
    return OBJECT({TEXT("id"), json_text(id)}, {TEXT("class"), json_text(TEXT("finding"))},
                  {TEXT("severity"), json_text(warning ? TEXT("warning") : TEXT("error"))},
                  {TEXT("message"), json_text(message)},
                  {TEXT("range"), range_for(report->files, file, error->span)}, {TEXT("actual"), actual},
                  {TEXT("lost"), json_null()}, {TEXT("expected"), expected}, {TEXT("host_fact"), json_null()},
                  {TEXT("related"), json_array(related)}, {TEXT("consequences"), empty}, {TEXT("fixes"), fixes},
                  {TEXT("doc"), json_text(format("diag/REFERENCE.md#{}", id))});
}

static struct json receipt(const struct check_options *options, int64_t started) {
    struct json buffer = options->stdin_as.length ? json_text(options->stdin_as) : json_null();
    struct json args = OBJECT({TEXT("host-pack"), json_null()}, {TEXT("profile"), json_null()},
                              {TEXT("sdk"), json_null()}, {TEXT("stdin-as"), buffer});
    struct json flags = OBJECT({TEXT("grammar-textmate"), json_bool(false)},
                               {TEXT("grammar-treesitter"), json_bool(false)},
                               {TEXT("help"), json_bool(false)}, {TEXT("json"), json_bool(true)},
                               {TEXT("overlays-stdin"), json_bool(false)}, {TEXT("release"), json_bool(false)},
                               {TEXT("stdin"), json_bool(options->input)}, {TEXT("strict"), json_bool(options->strict)},
                               {TEXT("unsigned"), json_bool(false)});
    struct json input = OBJECT({TEXT("args"), args}, {TEXT("flags"), flags},
                               {TEXT("host"), options->host.length ? json_text(options->host) : json_null()},
                               {TEXT("target"), options->entry.length ? json_text(options->entry) : json_null()});
    return OBJECT({TEXT("tool"), json_text(TEXT("exact"))}, {TEXT("version"), json_text(TEXT("0.1.0"))},
                  {TEXT("argv"), json_texts(options->argv)}, {TEXT("input"), input},
                  {TEXT("elapsed_ms"), json_u64((clock_monotonic() - started) / 1000000)});
}

static void collect_read(struct slice_list *read_files, const struct check_report *report) {
    if (!read_files)
        return;
    EACH (entry, report->files)
        if (!slice_list_has(*read_files, entry->key))
            PUSH(read_files, entry->key);
}

static int check_source(struct slice host, struct slice path, struct slice source, bool strict,
                        struct json_list *findings, struct json_list *holes,
                        const struct slice_slice_map *overlays, struct slice_list *read_files) {
    struct slice_option target = {host.length != 0, host};
    struct compile_session session = compile_session_for_target(target);
    if (overlays)
        EACH (entry, *overlays)
            slice_slice_map_put(&session.contract_overlays, entry->key, entry->value);
    struct check_report report = compile_session_check_path_source_for_target(&session, path, source, target);
    bool web = slice_is(host, "web");
    bool preview = !host.length && strict;
    bool admit = host.length || preview;
    EACH (item, report.diagnostics) {
        const struct compile_error *error = &item->error;
        bool undescribed = described_undescribed(error->id).some;
        if (!slice_is(error->pass, "warning") &&
            (preview || (!undescribed && !slice_is(error->id, "app-auth-source-secret"))))
            admit = false;
    }
    EACH (item, report.diagnostics) {
        if (web && admit && described_undescribed(item->error.id).some)
            continue;
        struct json diagnostic = finding(&item->error, &report);
        check_diagnostic_details(item, &report, &diagnostic, holes);
        PUSH(findings, diagnostic);
    }
    if (!admit) {
        collect_read(read_files, &report);
        return report.ok ? 0 : 1;
    }

    // Admission and publication must see the same editor buffer as the language check.
    slice_slice_map_put(&session.contract_overlays, path, source);
    struct slice canonical;
    if (path_canonical(path, &canonical, nullptr))
        slice_slice_map_put(&session.contract_overlays, canonical, source);
    if (web) {
        int result = web_check_site(path, &session, findings);
        struct slice_option parent = path_parent(path);
        struct manifest manifest = {};
        struct slice manifest_error = {};
        if (parent.some && manifest_read(parent.value.length ? parent.value : TEXT("."), &manifest, &manifest_error)) {
            struct json widgets = json_member(&manifest.json, TEXT("widgets"));
            if (widgets.kind == JSON_ARRAY && widgets.array.count)
                PUSH(findings, OBJECT({TEXT("id"), json_text(TEXT("check.warning"))},
                                      {TEXT("severity"), json_text(TEXT("warning"))},
                                      {TEXT("message"), json_text(TEXT("`widgets` in app.json has no effect on web. An iPhone app has them: run `exact build ios`."))},
                                      {TEXT("actual"), json_text(TEXT("widgets"))}));
        }
        collect_read(read_files, &report);
        return result;
    }
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    bool ok = compile_session_check_target_files(&session, path, &report.files, &compiled, &errors);
    if (ok && !preview) {
        struct plan *plan = compiled.kind == PORT_COMPILED_ORDINARY ? &compiled.ordinary.first
                                                                     : &compiled.collection.plan.plan;
        struct slice message = {};
        const struct source_map *map = compiled.kind == PORT_COMPILED_ORDINARY ? &compiled.ordinary.second
                                                                                : &compiled.collection.map;
        struct compile_error_list warnings = {};
        if (slice_in(host, "ios", "android")) {
            ok = check_mobile_host(plan, map, host, &message, &errors);
            check_mobile_warnings(plan, map, host, ok && report.ok, strict, &warnings);
        } else {
            ok = check_field_decorations(plan, host, &message);
            if (ok && slice_is(host, "macos")) {
                ok = check_engine_host(plan, map, host, &message, &errors) && !errors.count;
                bool account_collection = compiled.kind == PORT_COMPILED_COLLECTION
                                          && collection_plan_account_partition(&compiled.collection.plan).some;
                if (account_collection) {
                    uint32_t kept = 0;
                    EACH (error, errors) {
                        if (slice_in(error->id, "completion.exactAccount", "completion.exactSignIn",
                                     "completion.exactSignOut", "resource.exactAccount",
                                     "send.exactSignIn", "send.exactSignOut"))
                            continue;
                        errors.at[kept++] = *error;
                    }
                    errors.count = kept;
                    ok = !errors.count;
                }
            }
        }
        if ((warnings.count || errors.count) && map->sources) {
            const struct sources_sources *sources = map->sources;
            for (uint32_t i = 0; i < sources->paths.count && i < sources->texts.count; i++)
                slice_slice_map_put(&report.files, sources->paths.at[i], sources->texts.at[i]);
        }
        EACH (warning, warnings)
            PUSH(findings, finding(warning, &report));
        if (!ok && message.length)
            PUSH(&errors, {.message = message});
    }
    if (!preview && slice_in(host, "macos", "linux")) {
        struct slice_option parent = path_parent(path);
        struct manifest manifest = {};
        struct slice manifest_error = {};
        if (parent.some && manifest_read(parent.value.length ? parent.value : TEXT("."), &manifest, &manifest_error)) {
            struct json widgets = json_member(&manifest.json, TEXT("widgets"));
            if (widgets.kind == JSON_ARRAY && widgets.array.count)
                PUSH(findings, finding(&((struct compile_error){
                    .pass = TEXT("mobile-warning"),
                    .id = TEXT("widgets"),
                    .message = format("`widgets` in app.json has no effect on {}. An iPhone app has them: run `exact build ios`.", host),
                }), &report));
        }
    }
    if (ok && !preview && slice_in(host, "macos", "linux")) {
        struct slice_option parent = path_parent(path);
        struct manifest manifest = {};
        struct slice manifest_error = {};
        if (parent.some && manifest_read(parent.value.length ? parent.value : TEXT("."), &manifest, &manifest_error)) {
            struct slice root = parent.value.length ? parent.value : TEXT(".");
            const struct plan *checked_plan = compiled.kind == PORT_COMPILED_ORDINARY
                                                  ? &compiled.ordinary.first
                                                  : &compiled.collection.plan.plan;
            bool account_collection = compiled.kind == PORT_COMPILED_COLLECTION
                                      && collection_plan_account_partition(&compiled.collection.plan).some;
            if (slice_is(host, "macos") && account_collection) {
                struct macos_app_config config = {};
                struct slice config_error = {};
                struct slice_option name = path_file_name(root);
                bool parsed = macos_parse_config(&manifest.json, name.some ? name.value : TEXT("app"),
                                                 &config, &config_error);
                struct slice prohibited = {};
                if (parsed
                    && (config.window.keep_running || config.accessory || config.workspace.some
                        || config.document.kind == JSON_OBJECT || macos_launches_documents(&manifest.json)
                        || plan_reads_viewport(checked_plan) || manifest_has_rust_drawing(&manifest.json)
                        || plan_uses_account_named_multiple_windows(checked_plan)
                        || plan_requires_account_menus(checked_plan)
                        || plan_uses_account_navigation_chrome(checked_plan)
                        || plan_uses_account_host_commands(checked_plan)
                        || select_frames(checked_plan) || select_video(checked_plan)
                        || select_vectors(checked_plan)
                        || plan_uses_custom_fonts(checked_plan)
                        || plan_uses_account_native_events(checked_plan)))
                    prohibited = TEXT("The macOS account collection supports plain windows. Remove workspaces and document windows. Leave keepRunning and accessory off.");
                else if (path_is_file(path_join(root, TEXT("app.ibc"))))
                    prohibited = TEXT("Remove bundled `app.ibc` from this macOS account collection.");
                else if (path_is_file(path_join(root, TEXT("app.ts"))))
                    prohibited = TEXT("Remove app.ts from this macOS account collection.");
                else if (path_exists(path_join(root, TEXT("delivery.json"))))
                    prohibited = TEXT("Remove delivery.json from this macOS account collection.");
                else if (parsed && config.store)
                    prohibited = TEXT("Remove host.macos.store from this macOS account collection.");
                if (prohibited.length)
                    PUSH(&errors, ((struct compile_error){.message = prohibited}));
            }
            if (slice_is(host, "macos") && queries_has_app_sources(checked_plan)
                && !path_is_file(path_join(root, TEXT("app.ts")))) {
                struct macos_app_config config = {};
                struct slice config_error = {};
                struct slice_option name = path_file_name(root);
                if (macos_parse_config(&manifest.json, name.some ? name.value : TEXT("app"), &config,
                                       &config_error)
                    && config.rust_package.some) {
                    bool store = config.store && path_is_file(path_join(root, TEXT("store.rs")));
                    if (!store)
                        PUSH(&errors, ((struct compile_error){
                            .message = format("Use host.macos.store with store.rs to call {} on the Mac, or supply app.ts.",
                                              config.rust_package.value),
                        }));
                }
            }
            if (slice_is(host, "linux")) {
                struct activity_list activities = {};
                struct slice activity_error = {};
                struct json host_config = json_member(&manifest.json, TEXT("host"));
                struct json linux = json_member(&host_config, TEXT("linux"));
                struct json updates = json_member(&linux, TEXT("activityUpdates"));
                if (linux_activity_provider_selected(checked_plan, &manifest.json)
                    && manifest_live_activities(&manifest, &activities, &activity_error)) {
                    if (json_get(&linux, TEXT("activityUpdates"))) {
                        PUSH(&errors, ((struct compile_error){
                            .message = TEXT("Linux activity push requires a signed drawing release."),
                        }));
                    } else {
                        EACH (activity, activities)
                            if (activity->push && json_member(&updates, activity->kind).kind != JSON_STRING) {
                                struct slice message = format("Activity {} requires push. Set its public HTTPS URL in host.linux.activityUpdates for a signed drawing release.",
                                                              activity->kind);
                                if (queries_any_command(checked_plan, linux_delivery_command, nullptr))
                                    message = format("{} Linux live Rust queries also need support for delivery commands", message);
                                PUSH(&errors, ((struct compile_error){.message = message}));
                                break;
                            }
                    }
                }
            }
        }
    }
    EACH (error, errors)
        PUSH(findings, finding(error, &report));
    collect_read(read_files, &report);
    return ok && report.ok && !errors.count ? 0 : 1;
}

int check_one_host(struct slice host, struct slice path, struct slice source, bool strict,
                   struct json_list *findings) {
    struct json_list holes = {};
    return check_source(host, path, source, strict, findings, &holes, nullptr, nullptr);
}

static struct slice parse_options(struct check_options *options, int argc, char **argv) {
    options->argv = TEXTS(TEXT("exact"), TEXT("check"));
    for (int i = 0; i < argc; i++)
        PUSH(&options->argv, slice_of(argv[i]));
    for (int i = 0; i < argc; i++) {
        struct slice arg = slice_of(argv[i]);
        if (slice_is(arg, "--json"))
            options->json = true;
        else if (slice_is(arg, "--strict"))
            options->strict = true;
        else if (slice_is(arg, "--stdin"))
            options->input = true;
        else if (slice_is(arg, "--stdin-as") && i + 1 < argc)
            options->stdin_as = slice_of(argv[++i]);
        else if (!options->host.length && !options->entry.length &&
                 slice_in(arg, "ios", "macos", "android", "linux", "windows", "web"))
            options->host = arg;
        else if (!options->entry.length && arg.length && arg.at[0] != '-')
            options->entry = arg;
        else
            return format("Unexpected argument {}", arg);
    }
    if (options->stdin_as.length && !options->input)
        return TEXT("Add --stdin to check the text on stdin as the --stdin-as file, or omit --stdin-as to check a saved file.");
    return (struct slice){};
}

static struct slice check_stdin(struct slice *source) {
    const uint32_t limit = 16 * 1024 * 1024;
    struct u8_list bytes = {};
    while (bytes.count <= limit) {
        uint8_t block[8192];
        size_t n = limit + 1 - bytes.count;
        size_t got = fread(block, 1, n > sizeof block ? sizeof block : n, stdin);
        if (!got) {
            if (ferror(stdin))
                return format("cannot read stdin: {}", file_error_last().text);
            break;
        }
        struct u8_list chunk = {block, (uint32_t)got, (uint32_t)got};
        EXTEND(&bytes, chunk);
    }
    if (bytes.count > limit)
        return format("cannot read stdin: stdin exceeds {} byte limit", limit);
    *source = text_of_bytes(bytes);
    if (!text_is_utf8(*source))
        return TEXT("cannot read stdin: invalid UTF-8");
    return (struct slice){};
}

int check_contract(int argc, char **argv) {
    int64_t started = clock_monotonic();
    struct check_options options = {};
    struct slice issue = parse_options(&options, argc, argv);
    struct slice path = options.entry.length ? options.entry : TEXT("app.contract");
    if (options.stdin_as.length)
        path = options.stdin_as;
    else if (path_is_directory(path))
        path = path_join(path, TEXT("app.contract"));
    bool json = options.json;
    struct json_list findings = {}, holes = {};
    struct slice source = {}, cwd;
    struct file_error io = {};
    struct slice file = directory_current(&cwd, nullptr) ? path_join(cwd, path) : path;
    int status = 2;
    if (!issue.length && options.input)
        issue = check_stdin(&source);
    if (!issue.length && !options.input && !file_read_text(file, &source, &io)) {
        issue = format("{}: {}", file, io.text);
        status = 1;
    }
    if (issue.length) {
        struct check_report report = {.file = path};
        struct compile_error error = {.message = issue};
        if (status == 1)
            error.id = TEXT("contract-unreadable");
        struct json diagnostic = finding(&error, &report);
        if (status == 2) {
            json_set(&diagnostic, TEXT("id"), json_text(TEXT("cli.argument-malformed")));
            json_set(&diagnostic, TEXT("class"), json_text(TEXT("usage")));
            json_set(&diagnostic, TEXT("doc"), json_text(TEXT("diag/REFERENCE.md#cli.argument-malformed")));
            if (options.input)
                json_set(&diagnostic, TEXT("expected"), json_text(TEXT("UTF-8 text of at most 16 MiB")));
        }
        PUSH(&findings, diagnostic);
    } else {
        status = check_source(options.host, file, source, options.strict, &findings, &holes, nullptr,
                              nullptr);
        if (!options.host.length)
            check_configured(check_configured_hosts(file), file, source, &findings, &status);
    }
    uint32_t count = 0;
    EACH (item, findings) {
        struct json severity = json_member(item, TEXT("severity"));
        count += severity.kind == JSON_STRING && slice_is(severity.string, "error");
        if (options.strict && !status && severity.kind == JSON_STRING && slice_is(severity.string, "warning"))
            status = 1;
        if (!json) {
            struct json message = json_member(item, TEXT("message"));
            struct json range = json_member(item, TEXT("range"));
            struct json file = json_member(&range, TEXT("file"));
            if (file.kind == JSON_STRING)
                print_error(format("{}:{}:{} ", file.string, json_print(json_member(&range, TEXT("line"))),
                                   json_print(json_member(&range, TEXT("column")))));
            print_error(format("{}\n", message.string));
        }
    }
    if (!json) {
        if (!status)
            print(TEXT("OK\n"));
        return status;
    }
    struct json empty = json_array((struct json_list){});
    struct json result = OBJECT({TEXT("errors"), json_u64(count)}, {TEXT("file"), json_text(path)},
                                {TEXT("grammar"), json_null()}, {TEXT("holes"), json_array(holes)},
                                {TEXT("ok"), json_bool(!count)});
    if (status == 2)
        result = json_null();
    const struct slice verdicts[] = {TEXT("pass"), TEXT("findings"), TEXT("usage"), TEXT("environment"), TEXT("internal")};
    struct json report = OBJECT({TEXT("envelope"), json_u64(1)}, {TEXT("verb"), json_text(TEXT("check"))},
                                {TEXT("verdict"), json_text(verdicts[status])},
                                {TEXT("exit_code"), json_u64(status)}, {TEXT("result"), result},
                                {TEXT("findings"), json_array(findings)}, {TEXT("artifacts"), empty},
                                {TEXT("next"), empty}, {TEXT("receipt"), receipt(&options, started)});
    print(format("{}\n", json_print_pretty(report)));
    return status;
}

struct lsp_host_finding {
    struct json diagnostic;
    struct slice_list names;
};
LIST(lsp_host_finding_list, struct lsp_host_finding);

void check_lsp_hosts(struct slice_list hosts, struct slice path, struct slice source,
                     const struct slice_slice_map *overlays, struct json_list *findings,
                     struct slice_list *read_files) {
    struct slice_list read = {};
    struct json_list holes = {};
    check_source((struct slice){}, path, source, false, findings, &holes, overlays, &read);
    struct lsp_host_finding_list found = {};
    EACH (host, hosts) {
        struct json_list own = {};
        struct json_list own_holes = {};
        check_source(*host, path, source, false, &own, &own_holes, overlays, &read);
        EACH (item, own) {
            bool known = false;
            EACH (existing, *findings)
                known |= json_equal(*existing, *item);
            if (known)
                continue;
            struct lsp_host_finding *slot = nullptr;
            EACH (candidate, found)
                if (!slot && json_equal(candidate->diagnostic, *item))
                    slot = candidate;
            if (slot) {
                if (!slice_list_has(slot->names, *host))
                    PUSH(&slot->names, *host);
            } else
                PUSH(&found, ((struct lsp_host_finding){*item, {}}));
            if (!slot)
                PUSH(&found.at[found.count - 1].names, *host);
        }
    }
    EACH (own, found) {
        struct json message = json_member(&own->diagnostic, TEXT("message"));
        struct slice text = message.kind == JSON_STRING ? message.string : (struct slice){};
        json_set(&own->diagnostic, TEXT("message"),
                 json_text(format("[{}] {}", slice_join(own->names, TEXT(", ")), text)));
        PUSH(findings, own->diagnostic);
    }
    if (read_files)
        *read_files = read;
}
