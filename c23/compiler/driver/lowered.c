// contract/cli/src/lowered.rs
#include "driver.h"
#include "forma-params.h"

static void lowered_carry_package_calls(struct ast_file *file, struct ast_file *selected);
static bool lowered_compile_path_lowered(struct compile_cx *cx, struct slice path, struct slice src,
                                         struct capture_sites capture, bool surfaces, enum profile profile,
                                         struct compile_error_list *warned, struct path_mode mode,
                                         struct lowered_plan_source_map_option_pair *out,
                                         struct compile_error_list *error);

// Rust's `std::path::absolute`: the path itself when it is absolute, else joined to the current directory.
// It refuses the empty path.
static bool lowered_absolute(struct slice path, struct slice *out) {
    if (!path.length)
        return false;
    if (path_is_absolute(path)) {
        *out = path;
        return true;
    }
    struct slice current = {};
    struct file_error failure = {};
    if (!directory_current(&current, &failure))
        return false;
    *out = path_join(current, path);
    return true;
}

// lowered.rs:72-91
struct unit_compile_error_list_result_checked_diagnostics_pair lowered_check_path_with_holes(
    struct compile_cx *cx, struct slice path, struct slice src, struct compile_error_list *warnings) {
    struct checked_diagnostics checked = {};
    struct path_mode mode = {.kind = PATH_MODE_CHECK, .check = &checked};
    struct lowered_plan_source_map_option_pair plan = {};
    struct compile_error_list error = {};
    struct unit_compile_error_list_result_checked_diagnostics_pair result = {};
    // Render diagnostics need the sites from lowering, but no development map.
    result.first.ok =
        lowered_compile_path_lowered(cx, path, src, (struct capture_sites){.kind = CAPTURE_SITES_MAPPED},
                                     false, PROFILE_WEB, warnings, mode, &plan, &error);
    if (!result.first.ok)
        result.first.error = error;
    result.second = checked;
    return result;
}

// lowered.rs:117-121
bool lowered_answers_in_tests(struct slice package, struct slice operation, struct slice request) {
    bool clipboard_write = slice_equal(package, CLIPBOARD_PACKAGE_ID) && slice_equal(operation, WRITE_TEXT);
    return slice_starts(package, TEXT("@exact/")) && !clipboard_write
           && slice_starts(request, TEXT("schema:"));
}

// Calls of a module the session answers in tests get their provider bound.
static void lowered_carry_module(struct module_decl *m) {
    if (lowered_answers_in_tests(m->package, m->declared, m->request)
        && m->kind != MODULE_DECL_MODULE_KIND_EVENT && m->kind != MODULE_DECL_MODULE_KIND_SURFACE)
        local_bind_provider(m);
}

// lowered.rs:126-135
// No package runs without a host, so its calls wait on the session's call carrier. Unit commands
// need a private mutation to receive a test reply. `selected` is the program without the arms of
// other platforms, when there are any.
static void lowered_carry_package_calls(struct ast_file *file, struct ast_file *selected) {
    EACH (m, file->modules)
        lowered_carry_module(m);
    if (selected)
        EACH (m, selected->modules)
            lowered_carry_module(m);
}

// lowered.rs:143-201
static bool lowered_compile_path_lowered(struct compile_cx *cx, struct slice path, struct slice src,
                                         struct capture_sites capture, bool surfaces, enum profile profile,
                                         struct compile_error_list *warned, struct path_mode mode,
                                         struct lowered_plan_source_map_option_pair *out,
                                         struct compile_error_list *error) {
    struct slice app_root;
    TRY(driver_app_root(path, &app_root, error));
    // A file's syntax refusals do not stop the passes after it: they check
    // what parsed, and the refusals lead what they report (`Refused::join`).
    struct refused_refused refused = {};
    struct ast_file_compile_error_list_result_sources_sources_pair loaded =
        load_partial_with_sources(cx, path, src, app_root, &refused);
    struct sources_sources sources = loaded.second;
    if (mode.kind == PATH_MODE_CHECK) {
        struct slice_list paths = sources_sources_paths(&sources);
        for (uint32_t i = 0; i < paths.count && i < sources.texts.count; i++)
            slice_slice_map_put(&mode.check->texts, paths.at[i], sources.texts.at[i]);
    }
    struct compile_error_list own = {};
    struct lowered_plan_source_map_option_pair_compile_error_list_result compiled = {};
    if (!loaded.first.ok) {
        compiled.error = loaded.first.error;
    } else {
        struct ast_file file = loaded.first.value;
        bool hostless = cx->authored_test || capture.kind == CAPTURE_SITES_VERIFICATION;
        if (hostless && ast_file_collections(&file).count == 0)
            lowered_carry_package_calls(&file, sources.selected);
        struct compile_error_list *collect = warned ? &own : NULL;
        // A language check runs before the selected host admits collections and streams.
        bool checking = mode.kind == PATH_MODE_CHECK;
        enum component_tier tier = COMPONENT_TIER_FRAMES;
        struct u32_u32_u32_u32_tuple_hole_info_map *holes = NULL;
        if (checking)
            holes = &mode.check->holes;
        else
            tier = mode.compile;
        struct slice_option host = cx->page_target;
        bool web = host.some && slice_is(host.value, "web");
        sources.allow_web_options = checking || (cx->authored_test && web);
        struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple target = {
            capture, surfaces, profile, checking, tier, host};
        struct lowered_plan_source_map_option_pair value = {};
        struct compile_error_list errors = {};
        bool ok = selected_compile_loaded_lowered_with_holes(cx, path, app_root, file, sources, target,
                                                             collect, holes, &refused, &value, &errors);
        compiled.ok = ok;
        if (ok)
            compiled.value = value;
        else
            compiled.error = errors;
    }
    // A warning about a program some of which was refused may be about what
    // is missing: none is said until the syntax is whole.
    if (warned && refused.errors.count == 0)
        EXTEND(warned, own);
    return refused_refused_join_lowered_plan_source_map_option_pair(&refused, compiled, out, error);
}

// The development host can request declaration sites without component callers.
bool lowered_compile_mapped_in(struct compile_cx *cx, struct slice entry, struct slice source, bool verification,
                               struct port_compiled *out, struct compile_error_list *error) {
    struct capture_sites capture = {.kind = verification ? CAPTURE_SITES_VERIFICATION : CAPTURE_SITES_MAPPED};
    struct path_mode mode = {.kind = PATH_MODE_COMPILE, .compile = COMPONENT_TIER_FRAMES};
    struct lowered_plan_source_map_option_pair result;
    TRY(lowered_compile_path_lowered(cx, entry, source, capture, true, PROFILE_WEB, nullptr, mode, &result, error));
    if (result.first.kind != LOWERED_PLAN_ORDINARY || !result.second.some)
        return false;
    out->kind = PORT_COMPILED_ORDINARY;
    out->ordinary.first = result.first.ordinary;
    out->ordinary.second = result.second.value;
    return true;
}

// lowered.rs:218-320
bool lowered_compile_publication_in(struct compile_cx *cx, struct slice path, struct slice_option app,
                                    struct capture_sites capture, bool port, struct slice_option target,
                                    struct compile_error_list *warned,
                                    struct captured_manifest_option captured,
                                    struct lowered_plan_source_map_option_pair *out,
                                    struct compile_error_list *error) {
    struct slice source_dir;
    TRY(driver_app_root(path, &source_dir, error));
    struct slice root = source_dir;
    if (app.some) {
        struct file_error failure = {};
        if (!path_canonical(app.value, &root, &failure)) {
            struct compile_error diagnostic =
                helpers_name_error(TEXT("contract-use-unreadable"), format("{}: {}", app.value, failure.text),
                                   (struct syntax_span){});
            diagnostic.file = (struct slice_option){true, app.value};
            *error = compile_error_list_from_compile_error(diagnostic);
            return false;
        }
    }
    bool written_inside = false;
    if (app.some) {
        struct slice absolute_path = {};
        struct slice app_absolute = {};
        if (lowered_absolute(path, &absolute_path)) {
            struct slice lexical = resolve_lexical(absolute_path);
            written_inside = path_starts_with(lexical, root)
                             || (lowered_absolute(app.value, &app_absolute)
                                 && path_starts_with(lexical, resolve_lexical(app_absolute)));
        }
    }
    struct slice boundary = source_dir;
    if (path_starts_with(source_dir, root) || written_inside)
        boundary = root;
    struct entry_source source = {};
    struct compile_error read_error = {};
    if (!entry_file_read_entry_source(cx, boundary, path, &source, &read_error)) {
        *error = compile_error_list_from_compile_error(read_error);
        return false;
    }
    struct refused_refused refused = {};
    struct ast_file_sources_sources_pair_compile_error_list_result loaded = {};
    struct preflight_diagnostic_list diagnostics = {};
    if (!preflight_load_admitted(cx, path, &source, boundary, root, path_join(source_dir, TEXT("app.ts")),
                                 &refused, target, captured, &loaded, &diagnostics)) {
        struct compile_error_list mapped = {};
        EACH (diagnostic, diagnostics)
            PUSH(&mapped, preflight_diagnostic_compile_error(*diagnostic));
        *error = mapped;
        return false;
    }
    struct compile_error_list own = {};
    struct compile_error_list *collect = warned ? &own : NULL;
    struct lowered_plan_source_map_option_pair_compile_error_list_result compiled = {};
    if (!loaded.ok) {
        compiled.error = loaded.error;
    } else {
        struct ast_file file = loaded.value.first;
        struct sources_sources sources = loaded.value.second;
        // Preflight refuses the package calls that any other target cannot run beside a collection.
        if (cx->authored_test && (!target.some || slice_is(target.value, "web")))
            lowered_carry_package_calls(&file, sources.selected);
        // The bare plan has no host to answer streams. Web publication does, even
        // though it does not admit origin collections.
        sources.allow_web_options = target.some && slice_is(target.value, "web")
                                    && (port || capture.kind == CAPTURE_SITES_PUBLICATION);
        // All shipping targets (`CoreEngine` on Apple/Android/Desktop and `exact-static-web`)
        // execute Format-6 `FRAMES_FORMAT_DIGEST` framed components natively (`LLP 1243.002` D2/D3).
        // Collection-port builds still keep components inline inside `CollectionPlan` (via
        // `origin.is_some()`), while ordinary apps on the ported path use the same `Frames` tier
        // as `compile_path_mapped`.
        struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple options = {
            capture, true, PROFILE_WEB, port, COMPONENT_TIER_FRAMES, target};
        struct lowered_plan_source_map_option_pair value = {};
        struct compile_error_list errors = {};
        bool ok = lowered_compile_loaded_lowered(cx, path, root, file, sources, options, collect, &refused,
                                                 &value, &errors);
        compiled.ok = ok;
        if (ok)
            compiled.value = value;
        else
            compiled.error = errors;
    }
    if (warned && refused.errors.count == 0)
        EXTEND(warned, own);
    return refused_refused_join_lowered_plan_source_map_option_pair(&refused, compiled, out, error);
}

// lowered.rs:368-381
bool lowered_compile_loaded_lowered(
    struct compile_cx *cx, struct slice path, struct slice app_root, struct ast_file file,
    struct sources_sources sources,
    struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple target,
    struct compile_error_list *warned, struct refused_refused *refused,
    struct lowered_plan_source_map_option_pair *out, struct compile_error_list *error) {
    return selected_compile_loaded_lowered_with_holes(cx, path, app_root, file, sources, target, warned, NULL,
                                                      refused, out, error);
}
