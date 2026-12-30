// contract/cli/src/lowered.rs
#include "driver.h"
#include "sources/ts-source.h"

// The state that `finish` reads: what its closure captured.
struct lowered_finish_state {
    struct slice path;
    struct slice app_root;
    const struct ast_file *file;
    const struct manifest *manifest;
    const struct sources_sources *sources;
    const struct package_view_list *views;
    struct slice_option host;
    struct slice_option answers;
    bool every_arm;
    bool checking;
};

// The state of the account finalizer: `finish`, and where its errors go when it refuses.
struct lowered_account_state {
    const struct lowered_finish_state *finish;
    struct compile_error_list *finalization_errors;
    bool *has_finalization_errors;
};

// lowered.rs:427-436
static struct compile_error_list lowered_app_error(struct slice id, struct slice message, struct slice file) {
    return compile_error_list_from_compile_error((struct compile_error){
        .pass = TEXT("app"),
        .id = id,
        .message = message,
        .file = {true, file},
    });
}

// The manifest file of the app at `app_root`.
static struct slice lowered_app_json(struct slice app_root) {
    return path_join(app_root, TEXT("app.json"));
}

// lowered.rs:440-456: the refusal of an invalid manifest, written at `file`.
static struct compile_error_list lowered_invalid_manifest(struct slice message, struct slice file) {
    return lowered_app_error(TEXT("app-manifest"), message, file);
}

// A refusal of lowering, resolved to the source it is written in.
static struct compile_error_list lowered_refusal(const struct sources_sources *sources,
                                                 struct lower_error e) {
    struct compile_error error = compile_error_from_lower_error(e);
    return compile_error_list_from_compile_error(sources_sources_resolve(sources, error));
}

// lowered.rs:579-596: every error of `all` resolved to its source.
static struct compile_error_list lowered_resolve_all(const struct sources_sources *sources,
                                                     struct compile_error_list all) {
    struct compile_error_list out = {};
    EACH (e, all)
        PUSH(&out, sources_sources_resolve(sources, *e));
    return out;
}

// lowered.rs:634-637: the errors of `all` followed by the surface findings.
static struct compile_error_list lowered_joined(struct compile_error_list all,
                                                struct compile_error_list surface) {
    EXTEND(&all, compile_error_list_clone(surface));
    return all;
}

static bool lowered_has_id(struct compile_error_list list, struct slice id) {
    EACH (e, list)
        if (slice_equal(e->id, id))
            return true;
    return false;
}

// lowered.rs:411-421: the first screenshot step of a test for `host`.
static const struct test_steps_step *lowered_screenshot_step(const struct ast_file *file, struct slice host) {
    EACH (test, file->tests) {
        if (test->hosts.count && !slice_list_has(test->hosts, host))
            continue;
        EACH (step, test->steps)
            if (step->kind == TEST_STEPS_STEP_SCREENSHOT_REGION)
                return step;
    }
    return nullptr;
}

// lowered.rs:648-686: a route pattern refused by name.
static struct compile_error_list lowered_route_pattern(const struct sources_sources *sources,
                                                       struct slice name, struct syntax_span span) {
    struct lower_error e = {TEXT("route-pattern"),
                            format("Use valid UTF-8 escapes without separators or NUL in {}", name), span};
    return lowered_refusal(sources, e);
}

static bool lowered_invalid_route(struct slice path) {
    return !url_web_path_key(path, true).some;
}

// lowered.rs:509-511: the index of the source `name` in `file`.
static bool lowered_source_index(const struct ast_file *file, struct slice name, size_t *index) {
    for (size_t i = 0; i < file->sources.count; i++) {
        if (slice_equal(file->sources.at[i].name, name)) {
            *index = i;
            return true;
        }
    }
    return false;
}

static bool lowered_finish_plan(const struct lowered_finish_state *s, struct plan *plan,
                                struct compile_error_list *error);

// lowered.rs:661-745: the routes of the app, checked against the plan.
static bool lowered_check_routes(const struct lowered_finish_state *s, struct plan *plan,
                                 struct compile_error_list *error) {
    const struct ast_file *file = s->file;
    const struct routes_decl *routes = &file->routes.value;
    const struct sources_sources *sources = s->sources;
    const struct json *manifest_json = &s->manifest->json;
    struct json options = json_member(manifest_json, TEXT("web_routes"));
    bool web = sources->allow_web_options;
    if (web) {
        EACH (row, routes->rows) {
            if (slice_contains(row->pattern, TEXT("%")) && lowered_invalid_route(row->pattern)) {
                *error = lowered_route_pattern(sources, row->pattern, row->span);
                return false;
            }
        }
        EACH (row, routes->redirects) {
            struct slice from = row->from_pattern;
            if (!slice_contains(from, TEXT("%")))
                continue;
            // The host matches literal redirects by spelling. In a capture pattern, empty literals
            // between slashes are significant.
            struct slice path = url_canonical(from);
            if (slice_contains(path, TEXT("/:"))) {
                bool invalid_part = false;
                EACH (part, slice_split(path, TEXT("/")))
                    if (slice_contains(*part, TEXT("%")) && lowered_invalid_route(format("/{}", *part))) {
                        invalid_part = true;
                        break;
                    }
                if (invalid_part) {
                    *error = lowered_route_pattern(sources, format("redirect {}", from), row->span);
                    return false;
                }
            }
        }
    }
    if (web) {
        struct slice_list separated = {};
        struct slice message = {};
        if (!web_routes_separate_routes(manifest_json, plan, &separated, &message)) {
            struct lower_error e = {TEXT("route-unknown"), message, routes->span};
            *error = lowered_refusal(sources, e);
            return false;
        }
    }
    struct model_refusal shared_error = {};
    bool shared_value = false;
    bool shared_ok = core_route_check_open_patterns(plan, &shared_value, &shared_error);
    if (shared_ok && shared_value) {
        struct slice_option why = web_routes_shared_urls_refusal(plan);
        if (why.some) {
            struct syntax_span span = routes->span;
            struct slice message = why.value;
            // The first of the two capture settings that finds a pair wins.
            struct syntax_span_slice_pair_option pair = reserved_shared_urls(file, true);
            if (!pair.some)
                pair = reserved_shared_urls(file, false);
            if (pair.some) {
                span = pair.value.first;
                message = format("{}. {}.", pair.value.second, why.value);
            }
            struct lower_error e = {TEXT("route-pattern"), message, span};
            *error = lowered_refusal(sources, e);
            return false;
        }
    }
    bool plain = plan->route_params.count == 0 && plan->redirects.count == 0;
    bool reserved = json_equal(json_member(&options, TEXT("reserved_literals")), json_bool(true)) && plain;
    bool client_shell = web && json_equal(json_member(&options, TEXT("client_shell")), json_bool(true));
    // Separate documents, and the option in a plain table, can use Unicode literals.
    // The publisher refuses a conflict of output paths.
    bool patterns_only = web && reserved;
    EACH (r, plan->routes) {
        if (slice_equal(plan_str(plan, r->pages), STATIC_PAGES)
            || (web && !client_shell && slice_contains(plan_str(plan, r->pattern), TEXT(":")))) {
            patterns_only = true;
            break;
        }
    }
    bool whole = s->checking || client_shell || reserved;
    bool checked_failed = !shared_ok;
    struct model_refusal checked = shared_error;
    if (shared_ok && whole && !patterns_only) {
        struct slice canonical = {};
        struct model_refusal canonical_error = {};
        if (!core_route_canonical_url(plan, (struct slice_option){}, &canonical, &canonical_error)) {
            checked_failed = true;
            checked = canonical_error;
        }
    }
    if (checked_failed) {
        const struct route_decl *row = nullptr;
        EACH (candidate, routes->rows)
            if (slice_equal(candidate->name, checked.detail)) {
                row = candidate;
                break;
            }
        struct route_table table = core_route_route_table(plan);
        struct slice_option conflict = reserved_conflict(file, &table, checked.detail);
        struct lower_error e = {TEXT("route-pattern"),
                                conflict.some ? conflict.value : model_refusal_text(&checked),
                                row ? row->span : routes->span};
        *error = lowered_refusal(sources, e);
        return false;
    }
    return true;
}

// lowered.rs:755-768: a view of the plan, declared once the plan is lowered.
static void lowered_add_view(struct plan *plan, const struct package_view *v) {
    plan_add_view(plan, v->tag, (struct slice_slice_pair){v->extension, v->package}, v->displayed, v->binds,
                  v->agent);
}

// lowered.rs:644-775: the checks that run on the plan of every compile of the app.
static bool lowered_finish_plan(const struct lowered_finish_state *s, struct plan *plan,
                                struct compile_error_list *error) {
    const struct ast_file *file = s->file;
    const struct sources_sources *sources = s->sources;
    if (s->host.some && slice_in(s->host.value, "ios", "macos", "android", "linux", "windows"))
        theme_native_palette(plan);
    if (file->routes.some)
        TRY(lowered_check_routes(s, plan, error));
    if (s->answers.some) {
        struct slice why = {};
        if (!plan_bind_page_target(plan, s->answers.value, &why)) {
            *error = lowered_invalid_manifest(why, s->path);
            return false;
        }
    }
    struct slice_set placed = package_views_placed(plan);
    EACH (v, *s->views)
        if (slice_set_has(placed, v->tag))
            lowered_add_view(plan, v);
    EACH (entry, s->sources->views)
        if (!slice_set_has(placed, entry->value.tag)
            && slice_set_has(s->sources->linked_locals, entry->value.package))
            lowered_add_view(plan, &entry->value);
    if (!s->every_arm) {
        struct lower_error check = {};
        if (!package_views_check_names(plan, file, sources, &check)) {
            *error = lowered_refusal(sources, check);
            return false;
        }
    }
    TRY(packages_implementation_imports(s->path, s->app_root, plan, &s->manifest->json, error));
    return reach_from_manifest(s->path, s->app_root, file, plan, s->manifest, sources, error);
}

// lowered.rs:861-866: the checks of a plan without an account partition: the headers, then `finish`.
// Only an account partition can select the door that fills sealed headers.
static bool lowered_finish_without_account(const struct lowered_finish_state *s, struct plan *plan,
                                           struct compile_error_list *error) {
    if (s->host.some)
        TRY(auth_check_unsealed_headers(s->host.value, s->file, s->sources, error));
    return lowered_finish_plan(s, plan, error);
}

// lowered.rs:778-787: the account finalizer, which records the errors of `finish`.
static bool lowered_finish_account(void *context, struct plan *plan, struct lower_error *error) {
    struct lowered_account_state *account = context;
    struct compile_error_list errors = {};
    if (lowered_finish_plan(account->finish, plan, &errors))
        return true;
    *account->finalization_errors = errors;
    *account->has_finalization_errors = true;
    *error = (struct lower_error){
        TEXT("lower-account-admission"), TEXT("the account plan did not pass app admission"), {}};
    return false;
}

// lowered.rs:384-904
bool lowered_compile_loaded_once(
    struct compile_cx *cx, struct slice path, struct slice app_root, struct ast_file file,
    struct sources_sources sources,
    struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple arg5,
    struct compile_error_list *warned, struct u32_u32_u32_u32_tuple_hole_info_map *holes_out,
    struct refused_refused *refused, struct lowered_plan_source_map_option_pair *out,
    struct compile_error_list *error) {
    struct capture_sites capture = arg5.first;
    bool surfaces = arg5.second;
    enum profile profile = arg5.third;
    bool port = arg5.fourth;
    enum component_tier tier = arg5.fifth;
    struct slice_option host = arg5.sixth;
    // Arms of different platforms can use different packages of one short name.
    bool every_arm = cx->selected != nullptr;
    struct lower_error lower_err = {};
    if (!search_controls_check(&file, host, &lower_err)
        || !host_checks_selection_actions(&file, host, &lower_err)
        || !host_checks_sidebar_tabs(&file, host, &lower_err)
        || !host_checks_multiple_selects(&file, host, &lower_err)
        || !host_checks_icon_rows(&file, host, &lower_err) || !host_checks_alternates(&file, &lower_err)
        || !text_ranges_refuse(&file, host, &lower_err)) {
        *error = lowered_refusal(&sources, lower_err);
        return false;
    }
    if (host.some && !slice_is(host.value, "web")) {
        const struct test_steps_step *step = lowered_screenshot_step(&file, host.value);
        if (step) {
            struct lower_error screenshot = {};
            screenshot.id = TEXT("screenshot-target");
            screenshot.message =
                format("`{}` cannot compare screenshot regions. Mark this test `on web` and run "
                       "`exact test web`.",
                       host.value);
            screenshot.span = test_steps_step_span(step);
            *error = lowered_refusal(&sources, screenshot);
            return false;
        }
    }
    if (host.some && slice_in(host.value, "ios", "macos", "android", "linux", "web")) {
        if (slice_in(host.value, "linux", "web") || ast_file_collections(&file).count == 0)
            local_bind_native_calls(&file, host.value);
    }
    if (!sources.manifest.some) {
        struct manifest_slice_preflight_diagnostic_list_u8_list_tuple inspected = manifest_inspect(app_root);
        if (inspected.third.count) {
            struct compile_error_list failures =
                lowered_invalid_manifest(manifest_error_message(inspected.third), path);
            bool android_minimum = false;
            EACH (e, inspected.third)
                android_minimum |= slice_equal(e->pointer, MANIFEST_ANDROID_MINIMUM);
            if (android_minimum) {
                struct syntax_span_option minimum = manifest_android_minimum_span(inspected.fourth);
                failures.at[0].span = minimum.some ? minimum.value : (struct syntax_span){};
                failures.at[0].file = (struct slice_option){true, inspected.second};
            }
            *error = failures;
            return false;
        }
        sources.manifest = (struct manifest_option){true, inspected.first};
        sources.manifest_bytes = inspected.fourth;
    }
    const struct manifest *manifest = &sources.manifest.value;
    struct json web_routes = json_member(&manifest->json, TEXT("web_routes"));
    if (sources.allow_web_options) {
        struct slice message = {};
        if (!web_routes_admit_external_paths(&file, &manifest->json, &message)) {
            *error = lowered_invalid_manifest(message, lowered_app_json(app_root));
            return false;
        }
    } else if (host.some && json_get(&web_routes, TEXT("transition"))) {
        *error = lowered_invalid_manifest(
            TEXT("web_routes.transition requires the web publisher. Remove it from this target's app.json."),
            lowered_app_json(app_root));
        return false;
    }
    if (json_get(&manifest->json, TEXT("ndjson_posts"))) {
        *error = lowered_app_error(TEXT("ndjson-post-target"),
                                   TEXT("Build ndjson_posts with the Windows local-stream host. This target "
                                        "accepts only single replies "
                                        "to POST."),
                                   lowered_app_json(app_root));
        return false;
    }
    struct lower_error socket_err = {};
    if (!manifest_check_sockets(manifest, &file, host, sources.allow_web_options, &socket_err)) {
        *error = lowered_refusal(&sources, socket_err);
        return false;
    }
    bool tests = !host.some && (cx->authored_test || capture.kind == CAPTURE_SITES_VERIFICATION);
    bool has_streams = json_get(&manifest->json, TEXT("event_streams")) != nullptr;
    bool native = host.some && slice_in(host.value, "ios", "macos", "android", "linux", "windows");
    if (has_streams && native) {
        struct slice_event_stream_pair_list events = {};
        struct slice message = {};
        if (!manifest_event_streams(manifest, FIRST(file.components), &events, &message)) {
            *error = lowered_app_error(TEXT("app-manifest"), message, lowered_app_json(app_root));
            return false;
        }
    }
    if (has_streams && !tests && !sources.allow_web_options && !native) {
        *error = lowered_app_error(
            TEXT("event-stream-target"),
            TEXT("This target does not read event_streams. Remove the declaration and read a separate source "
                 "that answers once."),
            lowered_app_json(app_root));
        return false;
    }
    const struct json *streams = json_get(&manifest->json, TEXT("event_streams"));
    const struct ast_component *root = FIRST(file.components);
    if (streams && root) {
        struct size_list streamed = {};
        EACH (resource, root->resources) {
            if (!json_get(streams, resource->name))
                continue;
            size_t source_index = 0;
            if (!lowered_source_index(&file, resource->source, &source_index))
                continue;
            struct source_decl *source = &file.sources.at[source_index];
            PUSH(&streamed, source_index);
            const struct source_line *serving = nullptr;
            EACH (line, source->lines)
                if (slice_is(line->key, "origin")) {
                    serving = line;
                    break;
                }
            if (serving && host.some && native) {
                bool closes = resource->gate.some
                              && platform_arms_platform_closes(&file, root, &resource->gate.value, host.value,
                                                               PLATFORMS);
                if (!closes) {
                    struct lower_error e = {};
                    e.id = TEXT("source-line");
                    e.message =
                        format("Event stream `{}` cannot open `{}` on `{}`, where no server serves the app. "
                               "Remove `origin serving` and write an absolute `url`, such as "
                               "`https://api.example.com/events`.",
                               resource->name, source->name, host.value);
                    e.span = serving->span;
                    *error = lowered_refusal(&sources, e);
                    return false;
                }
            }
            struct slice live = source_form_word(SOURCE_FORM_LIVE);
            const struct source_line *found = nullptr;
            EACH (line, source->lines)
                if (slice_equal(line->key, live)) {
                    found = line;
                    break;
                }
            if (found) {
                struct lower_error e = {
                    TEXT("source-line"),
                    format("Event stream `{}` already keeps its answer up to date. Remove "
                           "`live` from `{}`.",
                           resource->name, source->name),
                    found->span};
                *error = lowered_refusal(&sources, e);
                return false;
            }
            struct slice timeout = source_form_word(SOURCE_FORM_TIMEOUT);
            found = nullptr;
            EACH (line, source->lines) {
                struct u32_option limit = {};
                struct slice limit_error = {};
                if (slice_equal(line->key, timeout)
                    && source_line_timeout_ms(line, false, &limit, &limit_error) && limit.some) {
                    found = line;
                    break;
                }
            }
            if (found) {
                struct lower_error e = {
                    TEXT("source-line"),
                    format("Event stream `{}` stays open, so a limit on the whole request would "
                           "end it. Remove `timeout` or clear the API default with `timeout none` "
                           "on `{}`, and set `idle_ms` in `event_streams` to end a silent stream.",
                           resource->name, source->name),
                    found->span};
                *error = lowered_refusal(&sources, e);
                return false;
            }
            struct slice refusal = source_form_word(SOURCE_FORM_REFUSAL);
            found = nullptr;
            EACH (line, source->lines) {
                struct slice_option field = {};
                struct slice field_error = {};
                if (slice_equal(line->key, refusal)
                    && source_line_refusal_field(line, false, &field, &field_error) && field.some) {
                    found = line;
                    break;
                }
            }
            if (found) {
                struct lower_error e = {
                    TEXT("source-line"),
                    format("Event stream `{}` does not read error bodies. Remove `refusal` or "
                           "clear the API default with `refusal none` on `{}`.",
                           resource->name, source->name),
                    found->span};
                *error = lowered_refusal(&sources, e);
                return false;
            }
        }
        // Every other use reads the declared shape, so it cannot share the source of a stream that adds `none`.
        EACH (source_at, streamed) {
            struct slice name = file.sources.at[*source_at].name;
            uint32_t readers = 0;
            uint32_t uses = 0;
            EACH (component, file.components)
                EACH (r, component->resources)
                    readers += slice_equal(r->source, name);
            EACH (s, streamed)
                uses += *s == *source_at;
            bool previews = manifest_previews(&file, name);
            file.sources.at[*source_at].streamed = readers == uses && !previews;
        }
    }
    struct slice_option_bool_pair targets = {host, sources.allow_web_options};
    // A target without the port refuses a collection: what it reports first is the types' refusals, then the port's.
    if (!port && ast_file_collections(&file).count) {
        if (cx->retention.some)
            retention_state_keep_paths(&cx->retention.value, sources_sources_paths(&sources));
        struct strings_strings *strings = nullptr;
        TRY(strings_load_with_manifest(app_root, manifest, &strings, error));
        struct lowered_plan_sites_option_pair compiled = {};
        struct compile_error_list compile_errors = {};
        if (!lowered_compile_file_lowered_with_holes(
                cx, &file, (struct slice_option_json_ref_pair){{true, app_root}, nullptr}, strings,
                (struct capture_sites_profile_bool_component_tier_tuple){capture, profile, false,
                                                                         COMPONENT_TIER_DEFS},
                nullptr, nullptr, nullptr, nullptr, targets, (struct slice_declared_view_map){}, &compiled,
                &compile_errors)) {
            *error = lowered_resolve_all(&sources, compile_errors);
            return false;
        }
        struct plan_sites_option_pair ordinary = lowered_ordinary(compiled);
        out->first = (struct lowered_plan){.kind = LOWERED_PLAN_ORDINARY, .ordinary = ordinary.first};
        out->second = (struct source_map_option){};
        if (ordinary.second.some)
            out->second = (struct source_map_option){
                true, source_map_new(ordinary.second.value, sources, app_root, file)};
        return true;
    }
    struct package_view_list views = {};
    if (!native_check(&file, manifest, sources.views, &sources, &refused->data_words, &views, error))
        return false;
    struct slice_declared_view_map declared_views = {};
    EACH (v, views)
        slice_declared_view_map_put(&declared_views, v->tag, declared_view_clone(&v->declared));
    struct compile_error_list picker_err = {};
    struct compile_error_list orientation_err = {};
    struct compile_error_list reminder_err = {};
    bool picker_ok = picker_check_manifest(&file, manifest, &picker_err);
    bool orientation_ok = orientationlock_check_manifest(&file, manifest, &orientation_err);
    bool reminder_ok = reminders_check_manifest(&file, manifest, &reminder_err);
    if (!picker_ok || !orientation_ok || !reminder_ok) {
        struct compile_error_list checks = !picker_ok        ? picker_err
                                           : !orientation_ok ? orientation_err
                                                             : reminder_err;
        *error = lowered_resolve_all(&sources, checks);
        return false;
    }
    // Surface findings join the compile's own refusals; neither hides the other.
    struct compile_error_list surface = {};
    if (surfaces) {
        struct slice_slice_list_map_option declared = {};
        struct compile_error surface_error = {};
        if (!surface_arguments(app_root, &declared, &surface_error)) {
            *error = compile_error_list_from_compile_error(surface_error);
            return false;
        }
        if (declared.some) {
            struct analyze_error_list analyze = {};
            if (!analyze_check_surface_arguments(&file, declared.value, &analyze))
                EACH (e, analyze)
                    PUSH(&surface, sources_sources_resolve(&sources, compile_error_from_analyze_error(*e)));
        }
    }
    if (cx->retention.some)
        retention_state_keep_paths(&cx->retention.value, sources_sources_paths(&sources));
    struct strings_strings *strings = nullptr;
    struct compile_error_list load_errors = {};
    if (!strings_load_with_manifest(app_root, manifest, &strings, &load_errors)) {
        *error = lowered_joined(load_errors, surface);
        return false;
    }
    bool checking = holes_out != nullptr;
    struct slice_option answers = host;
    if (!host.some && sources.hostless)
        answers = (struct slice_option){true, TEXT("web")};
    struct compile_error_list finalization_errors = {};
    bool has_finalization_errors = false;
    struct lowered_finish_state finish = {path,   app_root, &file,   manifest,  &sources,
                                          &views, host,     answers, every_arm, checking};
    struct lowered_account_state account = {&finish, &finalization_errors, &has_finalization_errors};
    struct capture_sites_profile_bool_component_tier_tuple target = {capture, profile, port, tier};
    struct json null_json = json_null();
    const struct json *json = manifest->declared ? &manifest->json : &null_json;
    struct slice_option_json_ref_pair assets = {{true, app_root}, json};
    struct lowered_plan_sites_option_pair compiled = {};
    struct compile_error_list compile_errors = {};
    bool compiled_ok = false;
    if (warned) {
        struct compile_error_list own = grants_check(&file, app_root, strings);
        EXTEND(&own, shortcuts_shortcut_warnings_with_manifest(&file, app_root, manifest, host));
        struct lower_error_option fallbacks = var_tokens_fallback_warning(sources.var_fallbacks);
        if (fallbacks.some)
            PUSH(&own, compile_error_warning(fallbacks.value));
        // A workspace's policy bounds what its compiler reads.
#if CONTRACT_TS_IMPORTS
        if (!cx->policy.some)
            EXTEND(&own, ts_module_scripts(app_root));
#endif
        compiled_ok = lowered_compile_file_lowered_with_holes(
            cx, &file, assets, strings, target, &own, lowered_finish_account, &account, holes_out, targets,
            declared_views, &compiled, &compile_errors);
        EACH (e, own)
            PUSH(warned, sources_sources_resolve(&sources, *e));
    } else {
        compiled_ok = lowered_compile_file_lowered_with_holes(
            cx, &file, assets, strings, target, nullptr, lowered_finish_account, &account, holes_out, targets,
            declared_views, &compiled, &compile_errors);
    }
    // An earlier try can leave errors that are not this result's.
    if (!compiled_ok && has_finalization_errors
        && lowered_has_id(compile_errors, TEXT("lower-account-admission"))) {
        *error = lowered_joined(finalization_errors, surface);
        return false;
    }
    if (!compiled_ok) {
        struct compile_error_list all = compile_errors;
        if (lowered_has_id(all, TEXT("type-child-resource"))) {
            struct compile_error_option missing = auth_missing_imported_account(app_root, &file);
            if (missing.some)
                INSERT(&all, 0, missing.value);
        }
        *error = lowered_joined(lowered_resolve_all(&sources, all), surface);
        return false;
    }
    if (surface.count) {
        *error = surface;
        return false;
    }
    struct lowered_plan lowered = compiled.first;
    struct sites_option sites = compiled.second;
    if (sites.some && sites.value.unpruned)
        TRY(lowered_finish_without_account(&finish, &sites.value.unpruned->first, error));
    if (lowered.kind == LOWERED_PLAN_ORDINARY) {
        TRY(lowered_finish_without_account(&finish, &lowered.ordinary, error));
        if (warned && sources.fetch_grants) {
            struct compile_error_option warning =
                fetch_grants_warning(sources.fetch_grants, &file, &lowered.ordinary, app_root);
            if (warning.some)
                PUSH(warned, warning.value);
        }
    } else if (!collection_plan_account_partition(&lowered.collection.first).some) {
        struct plan plan = plan_clone(collection_plan_plan(&lowered.collection.first));
        TRY(lowered_finish_without_account(&finish, &plan, error));
        if (!plan_equal(&plan, collection_plan_plan(&lowered.collection.first))) {
            struct lowered_plan enveloped = {};
            TRY(lowered_enveloped(path, plan, &lowered.collection.first, lowered.collection.second,
                                  &enveloped, error));
            lowered = enveloped;
        }
    }
    if (checking && sites.some && warned) {
        const struct plan *checked_plan = lowered.kind == LOWERED_PLAN_ORDINARY
                                              ? &lowered.ordinary
                                              : collection_plan_plan(&lowered.collection.first);
        termination_group(checked_plan, (struct sites_ref_sources_sources_ref_pair){&sites.value, &sources},
                          path, app_root, warned);
    }
    out->first = lowered;
    out->second = (struct source_map_option){};
    if (!checking && sites.some)
        out->second = (struct source_map_option){true, source_map_new(sites.value, sources, app_root, file)};
    return true;
}

// The text that Rust's derived `Debug` writes for a collection's refusal.
void collection_error_debug(struct builder *b, const struct collection_error *x);

// lowered.rs:907-934
// The collection envelope of `plan`, which the checks after lowering changed.
bool lowered_enveloped(struct slice path, struct plan plan, const struct collection_plan *collection,
                       struct u8_list original, struct lowered_plan *out, struct compile_error_list *error) {
    const struct collection_declaration *declaration = collection_plan_declaration(collection);
    struct collection_error refused;
    struct collection_plan_u8_list_pair made;
    uint64_t digest = 0;
    for (uint32_t i = 0; original.count >= 12 && i < 8; i++)
        digest |= (uint64_t)original.at[4 + i] << (8 * i);
    bool ok;
    if (digest == SERVED_PAGED_DIGEST) {
        struct collection_plan_paging_pair served;
        ok = collection_plan_decode_paged(original, COLLECTION_ADMISSION_OPEN, &served, &refused)
             && collection_plan_from_plan_paged(plan, collection_declaration_clone(declaration),
                                                &served.second, &made, &refused);
    } else {
        ok =
            collection_plan_encode(&plan, LIST_OF(struct collection_declaration_list, *declaration),
                                   &made.second, &refused)
            && collection_plan_decode_extended(made.second, COLLECTION_ADMISSION_OPEN, &made.first, &refused);
    }
    if (ok) {
        *out = (struct lowered_plan){LOWERED_PLAN_COLLECTION, .collection = {made.first, made.second}};
        return true;
    }
    struct builder text = {};
    collection_error_debug(&text, &refused);
    *error = LIST_OF(struct compile_error_list, {
                                                    .pass = TEXT("lower"),
                                                    .id = TEXT("lower-collection-envelope"),
                                                    .message = built(&text),
                                                    .file = {true, path},
                                                });
    return false;
}
