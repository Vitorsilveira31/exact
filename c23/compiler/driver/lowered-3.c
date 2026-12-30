// contract/cli/src/lowered.rs
#include "driver.h"

static bool lowered_has_keyed_call(const struct ast_file *file);
static bool lowered_compile_file_as_shared(
    struct compile_cx *cx, struct ast_file_ref_ast_file_ref_pair arg1, struct slice_option_json_ref_pair arg2,
    struct strings_strings *strings, struct capture_sites_profile_bool_component_tier_tuple arg4,
    struct compile_error_list *warned,
    bool (*finalize_account)(void *context, struct plan *, struct lower_error *error), void *context,
    struct u32_u32_u32_u32_tuple_hole_info_map *holes_out, struct slice_option_bool_pair arg8,
    struct slice_declared_view_map declared_views, struct lowered_plan_sites_option_pair *out,
    struct compile_error_list *error);

// Conversions of the errors of each pass into compile errors, in order.
static struct compile_error_list lowered_each_lower(struct lower_error_list all) {
    struct compile_error_list out = {};
    EACH (e, all)
        PUSH(&out, compile_error_from_lower_error(*e));
    return out;
}

static struct compile_error_list lowered_each_type(struct type_error_list all) {
    struct compile_error_list out = {};
    EACH (e, all)
        PUSH(&out, compile_error_from_type_error(*e));
    return out;
}

static struct compile_error_list lowered_each_analyze(struct analyze_error_list all) {
    struct compile_error_list out = {};
    EACH (e, all)
        PUSH(&out, compile_error_from_analyze_error(*e));
    return out;
}

// The lint of the views, after the errors of the passes before it.
static struct compile_error_list lowered_with_lint(const struct ast_file *file,
                                                   struct slice_declared_view_map views,
                                                   struct compile_error_list all) {
    EACH (e, lint_with_views(file, views))
        PUSH(&all, compile_error_from_lower_error(*e));
    return all;
}

// The platform named by `host`, when it is one of the known platforms.
static struct slice_option lowered_known_platform(struct slice_option host) {
    EACH (p, PLATFORMS)
        if (host.some && slice_equal(*p, host.value))
            return (struct slice_option){true, *p};
    return (struct slice_option){};
}

// Whether the manifest sets `web_routes.reserved_literals` to true.
static bool lowered_reserved_literals(const struct json *manifest) {
    struct json web_routes = json_member(manifest, TEXT("web_routes"));
    struct json reserved = json_member(&web_routes, TEXT("reserved_literals"));
    bool on = false;
    return json_is_bool(&reserved, &on) && on;
}

// The related locations of an error that a call includes, one for each span of the call.
static struct compile_error lowered_include_calls(struct compile_error error,
                                                  struct syntax_span_syntax_span_list_map calls) {
    struct slice_option element = described_undescribed(error.id);
    struct syntax_span_list *spans = syntax_span_syntax_span_list_map_get(calls, error.span);
    if (element.some && spans) {
        struct related_location_list related = {};
        EACH (span, *spans)
            PUSH(&related, ((struct related_location){
                               .span = *span, .note = format("This call includes the {}", element.value)}));
        error.related = related;
    }
    return error;
}

// Whether a refusal says that a call lost its frame.
static bool lowered_lost_component_key(const struct compile_error_list *all) {
    EACH (e, *all)
        if (slice_is(e->id, "lower-component-key"))
            return true;
    return false;
}

// The checks of a lowered plan that come after lowering: its delays, its pages and its unused
// components.
static bool lowered_check_built(const struct ast_file *file, const struct types_checked *checked,
                                struct slice_option host, struct slice_option page_target,
                                struct slice_declared_view_map declared_views,
                                const struct lowered_plan_sites_option_pair *built, struct task_list delays,
                                struct compile_error_list *error) {
    const struct plan *plan = built->first.kind == LOWERED_PLAN_ORDINARY
                                  ? &built->first.ordinary
                                  : collection_plan_plan(&built->first.collection.first);
    struct lower_error_list delay_errors = {};
    if (!vnext_check_delays(plan, delays, &delay_errors)) {
        *error = lowered_each_lower(delay_errors);
        return false;
    }
    struct slice_option target = host.some ? host : page_target;
    EACH (row, plan->resources) {
        if (!slice_equal(plan_str(plan, row->source), PAGE_SOURCE))
            continue;
        struct plan_value value = {};
        struct slice message = {};
        if (!facts_page_answer(plan, row->ty, target, &value, &message)) {
            const struct ast_component *root = &checked->expanded.root;
            struct resource_decl *decl = nullptr;
            EACH (r, root->resources)
                if (slice_equal(r->name, plan_str(plan, row->name))) {
                    decl = r;
                    break;
                }
            struct lower_error refusal = {
                .id = TEXT("bake-page-field"), .message = message, .span = decl ? decl->span : root->span};
            *error = LIST_OF(struct compile_error_list, compile_error_from_lower_error(refusal));
            return false;
        }
    }
    // A component nothing uses is not lowered; its literal values
    // are checked as the lint checks them (LLP 1156.005 D3).
    struct lower_error_list unused =
        lint_unused_with_views(file, (struct slice_declared_view_map_option){true, declared_views});
    if (unused.count) {
        *error = lowered_each_lower(unused);
        return false;
    }
    return true;
}

// The checked program of `file` when no types are reused. Holes are kept when the caller asks.
static bool lowered_check_fresh(const struct ast_file *file, bool mapped, bool verification,
                                struct u32_u32_u32_u32_tuple_hole_info_map *holes_out,
                                struct strings_strings *strings, struct types_checked *out,
                                struct type_error_list *error) {
    if (verification)
        return types_check_all_for_verification(file, tags_style, strings, out, error);
    if (holes_out) {
        struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair checked =
            types_check_all_with_holes(file, mapped, tags_style, strings);
        EACH (entry, checked.second)
            u32_u32_u32_u32_tuple_hole_info_map_put(
                holes_out,
                (struct u32_u32_u32_u32_tuple){entry->key.source_id, entry->key.line, entry->key.col,
                                               entry->key.end_col},
                entry->value);
        if (!checked.first.ok) {
            *error = checked.first.error;
            return false;
        }
        *out = checked.first.value;
        return true;
    }
    return types_check_all(file, mapped, tags_style, strings, out, error);
}

// The state the first try leaves for the later ones.
struct lowered_held {
    bool some;
    uint32_t warnings, paths;
    bool holes_some;
    struct u32_u32_u32_u32_tuple_hole_info_map holes;
    struct retention_state_option retention;
};

struct lowered_attempts {
    struct compile_cx *cx;
    const struct ast_file *file;
    struct slice_option_json_ref_pair assets;
    struct strings_strings *strings;
    struct capture_sites_profile_bool_component_tier_tuple target;
    struct compile_error_list *warned;
    bool (*finalize_account)(void *context, struct plan *, struct lower_error *error);
    void *finalize_context;
    struct u32_u32_u32_u32_tuple_hole_info_map *holes_out;
    struct slice_option_bool_pair targets;
    struct slice_declared_view_map declared_views;
    struct lowered_held held;
    bool tried;
};

// One try of `shared`, the file or its version with every call shared.
static bool lowered_compile_attempt(void *context, const struct ast_file *shared,
                                    struct lowered_plan_sites_option_pair_compile_error_list_result *out,
                                    struct compile_error_list *error) {
    struct lowered_attempts *a = context;
    bool later = a->tried;
    a->tried = true;
    if (a->held.some && later) {
        if (a->warned && a->warned->count > a->held.warnings)
            a->warned->count = a->held.warnings;
        if (a->cx->observed_paths && a->cx->observed_paths->count > a->held.paths)
            a->cx->observed_paths->count = a->held.paths;
        if (a->holes_out && a->held.holes_some)
            *a->holes_out = u32_u32_u32_u32_tuple_hole_info_map_clone(a->held.holes);
        a->cx->retention = retention_state_option_clone(a->held.retention);
    }
    struct lowered_plan_sites_option_pair value = {};
    struct compile_error_list errors = {};
    bool ok = lowered_compile_file_as_shared(
        a->cx, (struct ast_file_ref_ast_file_ref_pair){shared, a->file}, a->assets, a->strings, a->target,
        a->warned, a->finalize_account, a->finalize_context, a->holes_out, a->targets,
        slice_declared_view_map_clone(a->declared_views), &value, &errors);
    // No errors means that the build stopped where the design server asked.
    if (!ok && errors.count) {
        *error = errors;
        return false;
    }
    out->ok = ok;
    if (ok)
        out->value = value;
    else
        out->error = errors;
    return true;
}

// lowered.rs:938-943
struct plan_sites_option_pair lowered_ordinary(struct lowered_plan_sites_option_pair arg0) {
    if (arg0.first.kind != LOWERED_PLAN_ORDINARY)
        UNREACHABLE("a target without the port lowered one");
    return (struct plan_sites_option_pair){arg0.first.ordinary, arg0.second};
}

// lowered.rs:1013-1069
bool lowered_compile_file_lowered_with_holes(
    struct compile_cx *cx, const struct ast_file *file, struct slice_option_json_ref_pair assets,
    struct strings_strings *strings, struct capture_sites_profile_bool_component_tier_tuple target,
    struct compile_error_list *warned,
    bool (*finalize_account)(void *context, struct plan *, struct lower_error *error), void *context,
    struct u32_u32_u32_u32_tuple_hole_info_map *holes_out, struct slice_option_bool_pair targets,
    struct slice_declared_view_map declared_views, struct lowered_plan_sites_option_pair *out,
    struct compile_error_list *error) {
    // Each later try starts from what the build held before the first.
    bool again = owned_inlines_shared_calls(file) || lowered_has_keyed_call(file);
    struct lowered_attempts attempts = {
        .cx = cx,
        .file = file,
        .assets = assets,
        .strings = strings,
        .target = target,
        .warned = warned,
        .finalize_account = finalize_account,
        .finalize_context = context,
        .holes_out = holes_out,
        .targets = targets,
        .declared_views = declared_views,
    };
    if (again) {
        attempts.held.some = true;
        attempts.held.warnings = warned ? warned->count : 0;
        attempts.held.paths = cx->observed_paths ? cx->observed_paths->count : 0;
        attempts.held.holes_some = holes_out != nullptr;
        if (holes_out)
            attempts.held.holes = u32_u32_u32_u32_tuple_hole_info_map_clone(*holes_out);
        attempts.held.retention = retention_state_option_clone(cx->retention);
    }
    struct lowered_plan_sites_option_pair_compile_error_list_result inner = {};
    if (!lowered_or_keyed_lowered_plan_sites_option_pair_compile_error_list_result(
            file, lowered_compile_attempt, &attempts, &inner, error))
        return false;
    if (!inner.ok) {
        *error = inner.error;
        return false;
    }
    *out = inner.value;
    return true;
}

// lowered.rs:1071-1074
static bool lowered_has_keyed_call(const struct ast_file *file) {
    EACH (component, file->components)
        EACH (node, ast_node_walk(component->view))
            if (ast_node_is_keyed_use(*node))
                return true;
    return false;
}

// lowered.rs:1080-1096
bool lowered_or_keyed_lowered_plan_sites_option_pair_compile_error_list_result(
    const struct ast_file *file,
    bool (*compile)(void *context, const struct ast_file *,
                    struct lowered_plan_sites_option_pair_compile_error_list_result *out,
                    struct compile_error_list *error),
    void *context, struct lowered_plan_sites_option_pair_compile_error_list_result *out,
    struct compile_error_list *error) {
    if (owned_or_shared_lowered_plan_sites_option_pair_compile_error_list_result_compile_error_list(
            file, compile, context, out, error))
        return true;
    if (!lowered_lost_component_key(error))
        return false;
    struct ast_file kept = ast_file_clone(file);
    name_spans_vnext_mut(&kept.names)->keep_keyed_calls = true;
    if (owned_or_shared_lowered_plan_sites_option_pair_compile_error_list_result_compile_error_list(
            &kept, compile, context, out, error))
        return true;
    if (!lowered_lost_component_key(error))
        return false;
    return owned_or_shared_lowered_plan_sites_option_pair_compile_error_list_result_compile_error_list(
        file, compile, context, out, error);
}

// lowered.rs:1080-1096
bool lowered_or_keyed_plan(const struct ast_file *file,
                           bool (*compile)(void *context, const struct ast_file *, struct plan *out,
                                           struct compile_error_list *error),
                           void *context, struct plan *out, struct compile_error_list *error) {
    if (owned_or_shared_plan_compile_error_list(file, compile, context, out, error))
        return true;
    if (!lowered_lost_component_key(error))
        return false;
    struct ast_file kept = ast_file_clone(file);
    name_spans_vnext_mut(&kept.names)->keep_keyed_calls = true;
    if (owned_or_shared_plan_compile_error_list(&kept, compile, context, out, error))
        return true;
    if (!lowered_lost_component_key(error))
        return false;
    return owned_or_shared_plan_compile_error_list(file, compile, context, out, error);
}

// lowered.rs:1100-1372
// One compile of `file`, which is `authored` with the calls shared that it says.
static bool lowered_compile_file_as_shared(
    struct compile_cx *cx, struct ast_file_ref_ast_file_ref_pair arg1, struct slice_option_json_ref_pair arg2,
    struct strings_strings *strings, struct capture_sites_profile_bool_component_tier_tuple arg4,
    struct compile_error_list *warned,
    bool (*finalize_account)(void *context, struct plan *, struct lower_error *error), void *context,
    struct u32_u32_u32_u32_tuple_hole_info_map *holes_out, struct slice_option_bool_pair arg8,
    struct slice_declared_view_map declared_views, struct lowered_plan_sites_option_pair *out,
    struct compile_error_list *error) {
    const struct ast_file *file = arg1.first;
    const struct ast_file *authored = arg1.second;
    struct slice_option asset_root = arg2.first;
    const struct json *manifest = arg2.second;
    struct capture_sites capture = arg4.first;
    enum profile profile = arg4.second;
    bool port = arg4.third;
    enum component_tier tier = arg4.fourth;
    struct slice_option host = arg8.first;
    // Every arm of the whole program is checked, those for the web too.
    bool web_target = arg8.second || cx->selected != nullptr;
    bool mapped = capture_sites_is_mapped(capture);
    bool verification = capture.kind == CAPTURE_SITES_VERIFICATION;
    struct compile_error_list errs = {};

    // Lowering needs what types and analysis establish; when either refuses,
    // what it would find without them (tags, attribute names, literal values)
    // is reported in the same run.
    struct analyze_error route_error = {};
    if (!analyze_check_routes_root(file, true, &route_error)) {
        *error = LIST_OF(struct compile_error_list, compile_error_from_analyze_error(route_error));
        return false;
    }

    // Only ordinary plans can skip lowering. Other calls collect additional outputs
    // or finalize an account while lowering the collection port.
    bool cached = cx->cache && !verification && !holes_out && !port && !warned && !cx->retention.some;
    struct lowered_key key = {};
    if (cached)
        key = (struct lowered_key){
            .strings = strings,
            .asset_root = asset_root,
            .manifest = manifest ? (struct json_option){true, json_clone(*manifest)} : (struct json_option){},
            .capture = capture,
            .profile = profile,
            .tier = tier,
            .host = host,
            .web_target = web_target,
            .declared_views = slice_declared_view_map_clone(declared_views),
        };
    if (cached) {
        const struct cache_lowered *last = session_cache_reuse_lowered(cx->cache, authored, &key);
        if (last) {
            out->first =
                (struct lowered_plan){.kind = LOWERED_PLAN_ORDINARY, .ordinary = plan_clone(&last->plan)};
            out->second = sites_option_clone(last->sites);
            if (cx->observed_paths)
                EXTEND(cx->observed_paths, last->icon_paths);
            return true;
        }
    }

    // The design server can reuse checked types while rebuilding the plan.
    struct types_expanded_pair_option reused = {};
    if (!verification && cx->retention.some)
        reused = retention_state_reuse(&cx->retention.value, file, strings, mapped);
    struct types_checked checked = {};
    if (reused.some && !retained_verifying()) {
        checked = (struct types_checked){file, reused.value.first, reused.value.second};
    } else {
        struct types_checked fresh = {};
        struct type_error_list fresh_errors = {};
        if (!lowered_check_fresh(file, mapped, verification, holes_out, strings, &fresh, &fresh_errors)) {
            // Reused types where checking again refuses: stale.
            if (reused.some && cx->retention.some)
                retention_state_refused_fresh(&cx->retention.value);
            *error = lowered_with_lint(file, declared_views,
                                       hints_authored_action_hints(file, lowered_each_type(fresh_errors)));
            return false;
        }
        if (reused.some && cx->retention.some)
            retention_state_verify(
                &cx->retention.value, (struct types_ref_expanded_ref_pair){&fresh.types, &fresh.expanded},
                (struct types_ref_expanded_ref_pair){&reused.value.first, &reused.value.second});
        checked = fresh;
    }
    if (cx->selected)
        selected_declare_inferred_types(cx->selected, &checked);
    if (!port) {
        struct lower_error port_error = {};
        if (!collection_check_collection_port(file, &port_error)) {
            *error = LIST_OF(struct compile_error_list, compile_error_from_lower_error(port_error));
            return false;
        }
    }

    struct analysis analysis = {};
    struct analyze_error_list analysis_errors = {};
    bool analyzed = analyze_check_all(&checked, &analysis, &analysis_errors);
    struct lower_error_list lower_warnings = {};
    struct slice_option platform = lowered_known_platform(host);
    struct slice_option named_host = lowered_known_platform(host.some ? host : cx->page_target);
    struct lower_options lower_options = {
        .shortcut_platform = platform,
        .named_host = named_host,
        .hostless = cx->hostless,
        .android_target = host.some && slice_is(host.value, "android"),
        .ios_target = host.some && slice_is(host.value, "ios"),
        .web_target = web_target,
        .reserve_literals = false,
        .declared_views = slice_declared_view_map_clone(declared_views),
        .stop = cx->retention.some ? (struct stop_mode_option){true, cx->retention.value.stop}
                                   : (struct stop_mode_option){},
        .keep_design_scan = cx->retention.some,
        .offered_design_scan =
            cx->retention.some ? TAKE(&cx->retention.value.offered_scan) : (struct design_scan_option){},
        .observe_icon_paths = cx->observed_paths != nullptr || cached,
        .capture_framing_census = false,
        .record_reads = cached,
    };
    struct lower_capture captured = {};
    struct lowered_plan_sites_option_pair built = {};
    struct compile_error_list result_errors = {};
    bool ok = false;
    if (analyzed) {
        if (!vnext_eval_asserts(&checked, &errs)) {
            *error = errs;
            return false;
        }
        if (!assert_scenarios_eval_scenarios(&checked, &errs)) {
            *error = errs;
            return false;
        }
        struct slice_slice_list_map_option evaluated_pages = {};
        if (!route_pages_eval_route_pages(&checked, &evaluated_pages, &errs)) {
            *error = errs;
            return false;
        }
        const struct types_checked *lower_ref = &checked;
        struct ast_file cloned_file = {};
        struct types_checked lower_checked = {};
        if (evaluated_pages.some) {
            cloned_file = ast_file_clone(file);
            name_spans_vnext_mut(&cloned_file.names)->route_static_pages = evaluated_pages.value;
            lower_checked = types_checked_clone(&checked);
            lower_checked.file = &cloned_file;
            lower_ref = &lower_checked;
        }
        // With the option, a listed page also reserves its URL.
        lower_options.reserve_literals = (web_target && manifest && lowered_reserved_literals(manifest))
                                         || reserved_shared_urls(lower_ref->file, false).some;
        if (lower_options.reserve_literals) {
            struct type_error reserved_error = {};
            if (!reserved_check_reserved_paths(file, &checked.expanded.root, &reserved_error)) {
                *error = LIST_OF(struct compile_error_list, compile_error_from_type_error(reserved_error));
                return false;
            }
        }
        struct lower_error_list lower_errors = {};
        struct slice_option_json_ref_pair assets = {asset_root, manifest};
        bool lowered = entry_lower_admitted_with_options(
            lower_ref, assets, capture, profile, port, tier, warned ? &lower_warnings : nullptr,
            finalize_account, context, lower_options, &captured, &built, &lower_errors);
        if (!lowered)
            result_errors = lowered_each_lower(lower_errors);
        else
            ok = lowered_check_built(file, &checked, host, cx->page_target, declared_views, &built,
                                     captured.delays, &result_errors);
    } else {
        if (warned)
            lower_warnings = warnings(&checked, platform);
        result_errors = lowered_with_lint(
            file, declared_views, hints_authored_action_hints(file, lowered_each_analyze(analysis_errors)));
    }

    struct syntax_span_syntax_span_list_map calls = TAKE(&captured.unnamed_calls);
    if (!ok) {
        struct compile_error_list included = {};
        EACH (e, result_errors)
            PUSH(&included, lowered_include_calls(*e, calls));
        result_errors = included;
    }
    if (warned) {
        EACH (w, lower_warnings)
            PUSH(warned, lowered_include_calls(compile_error_warning(*w), calls));
    }
    if (cached && ok && built.first.kind == LOWERED_PLAN_ORDINARY) {
        struct lower_reads_option reads = TAKE(&captured.reads);
        if (cx->cache && reads.some) {
            struct cache_lowered *entry = NEW(struct cache_lowered);
            *entry = (struct cache_lowered){
                .file = ast_file_clone(authored),
                .key = key,
                .reads = reads.value,
                .plan = plan_clone(&built.first.ordinary),
                .sites = sites_option_clone(built.second),
                .icon_paths = slice_list_clone(captured.icon_paths),
            };
            cx->cache->lowered = entry;
        }
    }
    if (cx->observed_paths) {
        EXTEND(cx->observed_paths, captured.icon_paths);
        captured.icon_paths = (struct slice_list){};
    }
    if (cx->retention.some) {
        cx->retention.value.capture = captured;
        retention_state_keep(&cx->retention.value, file, strings, mapped, checked);
    }
    if (!ok) {
        *error = result_errors;
        return false;
    }
    *out = built;
    return true;
}
