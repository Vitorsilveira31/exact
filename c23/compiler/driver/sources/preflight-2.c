// contract/cli/src/sources/preflight.rs
#include "../driver.h"

MAP(function_bodies, struct slice, struct size_expr_ref_pair, slice_order);

// A package call that an entry's providers were selected for, with its requirements or refusal.
struct provider_use {
    struct slice name;
    struct slice_slice_syntax_span_pair_option_map operations;
    bool ok;
    const struct package_requirements *requirements;
    struct slice error;
};
LIST(provider_use_list, struct provider_use);

// What an entry outside the admitted file contributes: its packages, providers and refusals.
struct other_load {
    struct size_package_use_pair_list pkgs;
    struct size_web_provider_slice_result_map providers;
    struct ast_file_sources_sources_pair_compile_error_list_result *admitted_watch;
    struct compile_error_list edge_errors;
    struct compile_error_list refused_errors;
    struct preflight_diagnostic_list decl_diags;
    bool complete;
    bool platform_files;
    struct slice_set elsewhere;
    bool leaves_out;
};

struct other_result {
    struct size_package_use_pair_list pkgs;
    // `pkgs` with each site's source id moved past the units of the admitted entry.
    struct size_package_use_pair_list shifted;
    struct size_web_provider_slice_result_map providers;
};
LIST(other_result_list, struct other_result);

struct other_entry {
    struct slice path;
    struct slice key;
    struct slice src;
};
LIST(other_entry_list, struct other_entry);

// The closure `roots` of admission: which components an entry's files are admitted for.
struct admission_roots {
    struct watch_entry_option watch;
    struct slice_option watch_key;
    struct slice app_key;
    struct slice key;
    struct slice_list app_roots;
};

// The function bodies of every unit, built on the first lookup (`LazyCell` in the Rust).
struct body_lookup {
    const struct loader *loader;
    const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option *imports;
    bool built;
    struct function_bodies bodies;
};

static struct slice canonical_or(struct slice path) {
    struct slice canonical = {};
    struct file_error error = {};
    return path_canonical(path, &canonical, &error) ? canonical : path;
}

// The directory of `path` inside the app, as `admission_importer` names it.
static struct slice importer_of(struct slice path, struct slice app_root) {
    struct slice_option parent = path_parent(path);
    struct slice_option relative =
        parent.some ? path_strip_prefix(parent.value, app_root) : (struct slice_option){};
    return relative.some ? relative.value : (struct slice){};
}

static struct slice canonical_importer(struct slice path, struct slice app_root) {
    struct slice canonical = {};
    struct file_error error = {};
    return path_canonical(path, &canonical, &error) ? importer_of(canonical, app_root) : (struct slice){};
}

static int path_slice_order(const void *a, const void *b) {
    return path_order(*(const struct slice *)a, *(const struct slice *)b);
}

static int diagnostic_order(const void *a, const void *b) {
    return preflight_diagnostic_compare(a, b);
}

static struct bool_slice_list_pair admission_roots_of(const struct admission_roots *r, struct slice entry) {
    bool wrist = r->watch.some && r->watch_key.some && path_order(r->watch_key.value, entry) == 0;
    bool primary = path_order(entry, r->app_key) == 0 || (path_order(entry, r->key) == 0 && !wrist);
    struct slice_list names = {};
    if (primary)
        EXTEND(&names, r->app_roots);
    if (wrist)
        PUSH(&names, r->watch.value.component);
    return (struct bool_slice_list_pair){primary || !wrist, names};
}

// Moves each site of `packages` past the units of the admitted entry, as `others` does.
static struct size_package_use_pair_list shifted_packages(struct size_package_use_pair_list packages,
                                                          uint32_t after) {
    struct size_package_use_pair_list out = {};
    EACH (pair, packages) {
        struct package_use use = {.name = pair->second.name, .metadata = pair->second.metadata};
        EACH (site, pair->second.operations) {
            struct slice_syntax_span_pair_option at = site->value;
            if (at.some)
                at.value.second.source_id += after;
            slice_slice_syntax_span_pair_option_map_put(&use.operations, site->key, at);
        }
        PUSH(&out, ((struct size_package_use_pair){pair->first, use}));
    }
    return out;
}

static struct provider_use provider_use_of(struct slice name,
                                           struct slice_slice_syntax_span_pair_option_map operations,
                                           const struct web_provider_slice_result *selected) {
    struct provider_use use = {.name = name, .operations = operations};
    if (!selected->ok) {
        use.error = selected->error;
        return use;
    }
    struct package_requirements requirements = {};
    struct slice error = {};
    if (web_provider_requirements(&selected->value, &requirements, &error)) {
        use.ok = true;
        use.requirements = BOX(requirements);
    } else {
        use.error = error;
    }
    return use;
}

static void collect_providers(struct provider_use_list *out, struct size_package_use_pair_list packages,
                              const struct size_web_provider_slice_result_map *providers) {
    EACH (pair, packages) {
        const struct web_provider_slice_result *selected =
            size_web_provider_slice_result_map_get(*providers, pair->first);
        if (selected)
            PUSH(out, provider_use_of(pair->second.name,
                                      slice_slice_syntax_span_pair_option_map_clone(pair->second.operations),
                                      selected));
    }
}

static struct preflight_diagnostic_list diagnostics_split_off(struct preflight_diagnostic_list *list,
                                                              uint32_t at) {
    struct preflight_diagnostic_list tail = {};
    for (uint32_t i = at; i < list->count; i++)
        PUSH(&tail, list->at[i]);
    list->count = at;
    return tail;
}

// The scopes of an admitted import, or null for none.
static const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *scopes_of(
    const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option *option) {
    return option->some ? &option->value : nullptr;
}

static struct size_expr_ref_pair_option function_body(void *context, struct slice name) {
    struct body_lookup *lookup = context;
    if (!lookup->built) {
        lookup->built = true;
        for (size_t unit = 0; unit < lookup->loader->units.count; unit++) {
            EACH (f, lookup->loader->units.at[unit].file.fns) {
                struct slice key =
                    preflight_scoped(scopes_of(lookup->imports), unit, SCOPE_KIND_CALL, f->name);
                function_bodies_put(&lookup->bodies, key, (struct size_expr_ref_pair){unit, &f->body});
            }
        }
    }
    struct size_expr_ref_pair *found = function_bodies_get(lookup->bodies, name);
    return found ? (struct size_expr_ref_pair_option){true, *found} : (struct size_expr_ref_pair_option){};
}

// Loads one other entry of the app and reads what it contributes. `decl_files` is the admitted
// loader's own declaration files, which the entry's loader takes while it loads.
static struct other_load load_other_entry(struct loader *self, struct slice app_root, struct slice entry,
                                          struct entry_source source, const struct admission_roots *roots,
                                          const struct manifest *manifest, struct slice_option target,
                                          struct slice_list *lookups, bool capture_watch,
                                          struct slice_option watch_path,
                                          struct declaration_files *decl_files) {
    struct loader loader = loader_new(self->cx, app_root, entry, entry, source.text, source.key);
    SWAP(&loader.declaration_files, decl_files);
    struct slice_option boundary =
        REPLACE(&loader.declaration_files.boundary, (struct slice_option){true, app_root});
    struct entry_calls calls = loader_load_for_admission(
        &loader, source.key, source.text, admission_roots_of(roots, source.key),
        (struct slice_option){true, path_join(app_root, TEXT("app.ts"))}, manifest, target);
    bool complete = loader_complete(&loader);
    bool platform_files = loader_chooses_by_platform(&loader);
    struct slice_set elsewhere = loader_packages_elsewhere(&loader, &calls);
    bool leaves_out = entry_calls_leaves_out(&calls);
    struct size_package_use_pair_list pkgs = loader_packages(&loader, &calls);
    struct size_list indices = {};
    EACH (pair, pkgs)
        PUSH(&indices, pair->first);
    struct size_web_provider_slice_result_map providers =
        web_provider_source_web_providers(app_root, manifest, &loader.sources, indices, lookups);
    struct ast_file_sources_sources_pair_compile_error_list_result *admitted_watch = nullptr;
    if (capture_watch && watch_path.some && path_order(watch_path.value, loader.root_given) == 0
        && complete) {
        loader.sources.package_admission = loader_package_records(&loader, pkgs, providers);
        loader.sources.admission_importer = canonical_importer(loader.sources.paths.at[0], app_root);
        loader.sources.manifest = (struct manifest_option){true, manifest_clone(manifest)};
        struct ast_file_compile_error_list_result loaded = {};
        loaded.ok =
            loader_finish(&loader, loader.root_given, (struct unit_compile_error_list_result){.ok = true},
                          &loaded.value, &loaded.error);
        struct refused_refused refused = TAKE(&loader.refused);
        struct ast_file_sources_sources_pair_compile_error_list_result joined = {};
        joined.ok = refused_refused_join_ast_file(&refused, loaded, &joined.value.first, &joined.error);
        if (joined.ok)
            joined.value.second = loader.sources;
        admitted_watch = BOX(joined);
    }
    loader.declaration_files.boundary = boundary;
    SWAP(&loader.declaration_files, decl_files);
    return (struct other_load){
        .pkgs = pkgs,
        .providers = providers,
        .admitted_watch = admitted_watch,
        .edge_errors = loader.edge_errors,
        .refused_errors = loader.refused.errors,
        .decl_diags = loader.declaration_diagnostics,
        .complete = complete,
        .platform_files = platform_files,
        .elsewhere = elsewhere,
        .leaves_out = leaves_out,
    };
}

// preflight.rs:338-809
struct preflight_diagnostic_list loader_admit_document(
    struct loader *self, struct slice app_root, struct slice key, struct slice_option src,
    struct slice_option data_module, struct slice_option target,
    struct manifest_slice_preflight_diagnostic_list_u8_list_tuple document, struct package_use_list saved,
    bool capture_watch, bool check_watch) {
    self->cx->page_target = target;
    struct manifest manifest = document.first;
    struct slice path = document.second;
    struct preflight_diagnostic_list diagnostics = document.third;
    struct u8_list bytes = document.fourth;
    uint32_t inspected = diagnostics.count;
    struct issues issues = issues_new(path, &diagnostics);
    if (target.some && !slice_list_has(MODULE_TARGETS, target.value)) {
        issues_named(&issues, TEXT("manifest-target-unknown"), TEXT(""), target.value,
                     format("Choose a target from {} instead of `{}`.",
                            slice_join(MODULE_TARGETS, TEXT(", ")), target.value));
    }
    bool standalone_apple = !target.some || slice_in(target.value, "ios", "macos");
    struct slice reason = {};
    if (!manifest_admit_data_actor(&manifest, standalone_apple, true, &reason))
        issues_add(&issues, TEXT("contract-module-target-unsupported"), TEXT("/dataActor"), reason);
    if (target.some && !slice_is(target.value, "ios") && json_get(&manifest.json, TEXT("controls")))
        issues_add(
            &issues, TEXT("contract-module-target-unsupported"), TEXT("/controls"),
            format("Remove controls for {}. Recording controls require a standalone iOS development build.",
                   target.value));
    if (target.some && !slice_is(target.value, "ios")) {
        struct json alternate = json_member(&manifest.json, TEXT("alternate_icons"));
        struct json_list *sets = json_is_array(&alternate);
        if (sets && sets->count)
            issues_add(&issues, TEXT("contract-module-target-unsupported"), TEXT("/alternate_icons"),
                       format("Remove alternate_icons for {} or build for iOS.", target.value));
    }
    if (target.some && manifest_frame_health_core(&manifest)) {
        struct json host_block = json_member(&manifest.json, TEXT("host"));
        struct json ios_block = json_member(&host_block, TEXT("ios"));
        struct json minimum_os = json_member(&ios_block, TEXT("minimumOS"));
        struct slice version = {};
        struct u32_option minimum = {};
        if (json_is_text(&minimum_os, &version)) {
            struct slice major = version, rest = {};
            if (!slice_split_once(version, TEXT("."), &major, &rest))
                major = version;
            uint32_t number = 0;
            if (slice_u32(major, &number))
                minimum = (struct u32_option){true, number};
        }
        if (!slice_is(target.value, "ios") || !minimum.some || minimum.value < 18)
            issues_add(&issues, TEXT("contract-module-target-unsupported"), TEXT("/frame_health/mode"),
                       format("Cannot collect frame_health on {} with this manifest. Set frame_health.mode "
                              "to \"off\" or build for iOS with host.ios.minimumOS of 18.0 or later.",
                              target.value));
    }
    struct json surfaces_json = json_member(&manifest.json, TEXT("surfaces"));
    struct slice_json_map *surfaces = json_is_object(&surfaces_json);
    if (surfaces && surfaces->count) {
        static const struct slice_slice_pair SURFACE_HOSTS[] = {
            {TEXT("android"), TEXT("Android")},
            {TEXT("windows"), TEXT("Windows")},
        };
        for (size_t i = 0; i < sizeof SURFACE_HOSTS / sizeof *SURFACE_HOSTS; i++) {
            if (slice_list_has(preflight_selected_targets(&manifest.json, target), SURFACE_HOSTS[i].first))
                issues_add(&issues, TEXT("contract-module-target-unsupported"), TEXT("/surfaces"),
                           format("{} does not draw app surfaces yet. Build this app for iOS, macOS, Linux "
                                  "or the web, or leave the canvas out.",
                                  SURFACE_HOSTS[i].second));
        }
    }
    struct json launch = json_member(&manifest.json, TEXT("launch"));
    struct json_list *parts = json_is_array(&launch);
    if (target.some && slice_is(target.value, "ios") && parts) {
        for (size_t index = 0; index < parts->count; index++) {
            struct slice name = {};
            if (!json_is_text(&parts->at[index], &name))
                continue;
            issues_named(&issues, TEXT("contract-module-target-unsupported"), format("/launch/{}", index),
                         name,
                         format("iOS cannot run the `{}` launch module or read `moduleConfig.{}`. Remove "
                                "`{}` from `launch` in app.json for iOS.",
                                name, name, name));
        }
    }
    self->declaration_files.boundary = (struct slice_option){true, self->app_root};
    struct slice app = path_join(app_root, TEXT("app.contract"));
    struct watch_entry_option watch = {};
    if (check_watch) {
        struct watch_entry_option found = {};
        struct slice watch_error = {};
        if (manifest_watch(&manifest, &found, &watch_error))
            watch = found;
    }
    struct slice_option watch_path = {};
    if (watch.some)
        watch_path = (struct slice_option){true, path_join(app_root, watch.value.source)};
    struct slice_list app_roots = {};
    struct widget_list widgets = {};
    struct slice widget_error = {};
    if (!manifest_widgets(&manifest, &widgets, &widget_error))
        widgets = (struct widget_list){};
    EACH (widget, widgets)
        PUSH(&app_roots, widget->component);
    struct activity_list activities = {};
    struct slice activity_error = {};
    if (!manifest_live_activities(&manifest, &activities, &activity_error))
        activities = (struct activity_list){};
    EACH (activity, activities)
        PUSH(&app_roots, activity->component);
    struct slice app_key = canonical_or(app);
    struct slice_option watch_key = {};
    if (watch_path.some)
        watch_key = (struct slice_option){true, canonical_or(watch_path.value)};
    struct admission_roots roots = {watch, watch_key, app_key, key, app_roots};
    struct entry_calls calls = {};
    if (src.some)
        calls = loader_load_for_admission(self, key, src.value, admission_roots_of(&roots, key), data_module,
                                          &manifest, target);
    struct other_result_list other_results = {};
    struct slice_list provider_lookups = {};
    bool observing = self->cx->observed_paths != nullptr;
    struct slice_list *lookups = observing ? &provider_lookups : nullptr;
    bool roster_complete = loader_complete(self);
    bool by_platform = loader_chooses_by_platform(self);
    self->sources.platform = by_platform ? target : (struct slice_option){};
    struct slice_set used_elsewhere = loader_packages_elsewhere(self, &calls);
    bool leaves_out_calls = entry_calls_leaves_out(&calls);
    struct other_entry_list other_entries = {};
    struct slice_list entry_paths = {};
    if (src.some && watch_key.some && path_order(watch_key.value, key) == 0)
        PUSH(&entry_paths, app);
    if (watch_path.some)
        PUSH(&entry_paths, watch_path.value);
    SORT(&entry_paths, path_slice_order);
    DEDUP(&entry_paths, path_slice_order);
    struct slice admitted = src.some ? key : app_key;
    for (uint32_t i = 0; i < entry_paths.count; i++) {
        struct slice entry = entry_paths.at[i];
        struct slice other_key = canonical_or(entry);
        if (path_order(other_key, admitted) == 0)
            continue;
        struct entry_source source = {};
        struct compile_error read_error = {};
        if (!entry_file_read_entry_source(self->cx, app_root, entry, &source, &read_error)) {
            roster_complete = false;
            read_error.file = (struct slice_option){true, entry};
            PUSH(&self->edge_errors, read_error);
            continue;
        }
        struct declaration_files decl_files = TAKE(&self->declaration_files);
        struct other_load loaded = load_other_entry(self, app_root, entry, source, &roots, &manifest, target,
                                                    lookups, capture_watch, watch_path, &decl_files);
        self->declaration_files = decl_files;
        roster_complete = roster_complete && loaded.complete;
        by_platform = by_platform || loaded.platform_files;
        leaves_out_calls = leaves_out_calls || loaded.leaves_out;
        EACH (name, loaded.elsewhere)
            slice_set_add(&used_elsewhere, *name);
        if (loaded.admitted_watch)
            self->sources.admitted_watch = loaded.admitted_watch;
        EXTEND(&self->edge_errors, loaded.edge_errors);
        EXTEND(&self->edge_errors, loaded.refused_errors);
        EXTEND(&self->declaration_diagnostics, loaded.decl_diags);
        struct other_result result = {.pkgs = loaded.pkgs, .providers = loaded.providers};
        PUSH(&other_results, result);
        struct other_entry other = {entry, source.key, source.text};
        PUSH(&other_entries, other);
    }
    loader_check_local_tags(self, &manifest);
    struct slice_set unused = {};
    if (roster_complete) {
        struct size_package_use_pair_list own_packages = loader_packages(self, &calls);
        struct slice_set used = {};
        EACH (pair, own_packages)
            slice_set_add(&used, pair->second.name);
        EACH (other, other_results)
            EACH (pair, other->pkgs)
                slice_set_add(&used, pair->second.name);
        EACH (name, used_elsewhere)
            slice_set_add(&used, *name);
        EACH (package, saved)
            slice_set_add(&used, package->name);
        unused = preflight_unused_packages(&manifest, used);
    }
    if (by_platform && unused.count) {
        struct slice_set listed = slice_set_clone(unused);
        if (src.some) {
            struct driver_sources_platform_entry entry = {
                .root = self->app_root,
                .path = self->root_given,
                .key = key,
                .src = src.value,
                .roots = admission_roots_of(&roots, key),
                .data_module = data_module,
            };
            loader_keep_unused_everywhere(self, &entry, &manifest, &unused);
        }
        struct slice module = path_join(app_root, TEXT("app.ts"));
        EACH (other, other_entries) {
            struct driver_sources_platform_entry entry = {
                .root = app_root,
                .path = other->path,
                .key = other->key,
                .src = other->src,
                .roots = admission_roots_of(&roots, other->key),
                .data_module = (struct slice_option){true, module},
            };
            loader_keep_unused_everywhere(self, &entry, &manifest, &unused);
        }
        EACH (name, listed) {
            if (!slice_set_has(unused, *name))
                slice_set_add(&used_elsewhere, *name);
        }
    }
    self->sources.used_elsewhere = used_elsewhere;
    self->leaves_out_calls = by_platform || leaves_out_calls;
    struct size_package_use_pair_list own = loader_packages(self, &calls);
    if (target.some && !slice_is(target.value, "web")) {
        struct slice host = target.value;
        bool beside_collection = false;
        for (uint32_t i = 0; i < self->units.count && !beside_collection; i++)
            beside_collection = ast_file_collections(&self->units.at[i].file).count > 0;
        if (beside_collection) {
            loader_refuse_calls_beside_collection(self, own, host, &issues);
        } else {
            struct slice_list drawing = manifest_rust_drawing_keys(&manifest);
            if ((slice_is(host, "ios") || slice_is(host, "macos")) && drawing.count) {
                struct slice feature = drawing.at[0];
                EACH (pair, own) {
                    const struct package_use *reader = &pair->second;
                    if (slice_equal(reader->name, BROWSER_PACKAGE_ID)
                        && slice_slice_syntax_span_pair_option_map_has(reader->operations, OPEN)) {
                        preflight_needs_standalone(&issues, OPEN, reader->name, host, feature);
                        break;
                    }
                }
            }
        }
    }
    // Each loaded interface's web provider is selected once: admission
    // checks its requirements and the package record keeps the same one.
    struct size_list own_indices = {};
    EACH (pair, own)
        PUSH(&own_indices, pair->first);
    struct size_web_provider_slice_result_map own_providers =
        web_provider_source_web_providers(app_root, &manifest, &self->sources, own_indices, lookups);
    struct saved_package_list admission = loader_package_records(self, own, own_providers);
    // The sources of another entry come after those of this one.
    uint32_t after = self->units.count;
    for (uint32_t i = 0; i < other_results.count; i++)
        other_results.at[i].shifted = shifted_packages(other_results.at[i].pkgs, after);
    // The provider's requirements apply to what the interface reaches
    // wherever web is among the targets the requirements are checked for.
    struct slice_list targets = preflight_selected_targets(&manifest.json, target);
    bool web = targets.count == 0 || slice_list_has(targets, TEXT("web"));
    struct provider_use_list providers = {};
    if (web) {
        collect_providers(&providers, own, &own_providers);
        for (uint32_t i = 0; i < other_results.count; i++)
            collect_providers(&providers, other_results.at[i].shifted, &other_results.at[i].providers);
    }
    struct package_use_list selected = {};
    EACH (pair, own)
        PUSH(&selected, pair->second);
    for (uint32_t i = 0; i < other_results.count; i++) {
        EACH (pair, other_results.at[i].shifted)
            PUSH(&selected, pair->second);
    }
    EACH (provider, providers) {
        if (provider->ok) {
            struct package_use use = {
                .name = provider->name,
                .metadata = provider->requirements,
                .operations = provider->operations,
            };
            PUSH(&selected, use);
            continue;
        }
        struct slice code = TEXT("bake-implementation-missing");
        struct slice remedy = provider->error;
        struct slice head = {}, tail = {};
        if (slice_split_once(provider->error, TEXT(": "), &head, &tail)) {
            code = head;
            remedy = tail;
        }
        issues_named(&issues, code, format("/implementations/{}/web", preflight_segment(provider->name)),
                     provider->name, remedy);
    }
    // app.json lists a package for every host.
    EACH (name, self->sources.used_elsewhere) {
        struct package_use use = {.name = *name};
        PUSH(&selected, use);
    }
    preflight_check_packages(app_root, &issues, &manifest, target, selected, saved, unused);
    EXTEND(issues.diagnostics, self->declaration_diagnostics);
    self->declaration_diagnostics = (struct preflight_diagnostic_list){};
    EACH (error, self->refused.errors)
        PUSH(issues.diagnostics, preflight_source_diagnostic(*error, self->root_given));
    EACH (error, self->edge_errors)
        PUSH(issues.diagnostics, preflight_source_diagnostic(*error, self->root_given));
    struct preflight_diagnostic_list judged = diagnostics_split_off(&diagnostics, inspected);
    if (!target.some && src.some) {
        struct driver_sources_platform_entry entry = {
            .root = self->app_root,
            .path = self->root_given,
            .key = key,
            .src = src.value,
            .roots = admission_roots_of(&roots, key),
            .data_module = data_module,
        };
        struct manifest_ref_slice_u8_list_triple document_refs = {&manifest, path, bytes};
        loader_keep_refusals_of_hosts(self, &entry, app_root, document_refs, check_watch, &judged);
    }
    EXTEND(&diagnostics, judged);
    SORT(&diagnostics, diagnostic_order);
    DEDUP(&diagnostics, diagnostic_order);
    if (observing)
        EXTEND(self->cx->observed_paths, provider_lookups);
    self->sources.package_admission = admission;
    self->sources.admission_importer = importer_of(key, self->app_root);
    self->sources.manifest = (struct manifest_option){true, manifest};
    self->sources.manifest_bytes = bytes;
    return diagnostics;
}

// preflight.rs:811-815
bool loader_complete(const struct loader *self) {
    return self->edge_errors.count == 0 && self->refused.errors.count == 0
           && self->declaration_diagnostics.count == 0;
}

// preflight.rs:817-872
struct entry_calls loader_load_for_admission(struct loader *self, struct slice key, struct slice src,
                                             struct bool_slice_list_pair arg3,
                                             struct slice_option data_module, const struct manifest *manifest,
                                             struct slice_option target) {
    bool primary = arg3.first;
    struct slice_list names = arg3.second;
    bool clipboard = preflight_lists_package(manifest, TEXT("@exact/clipboard"));
    self->keep_going = true;
    struct compile_error_list load_errors = {};
    if (!loader_load_source(self, key, src, 0, &load_errors))
        EXTEND(&self->edge_errors, load_errors);
    if (self->units.count == 0) {
        self->keep_going = false;
        return (struct entry_calls){};
    }
    struct compile_error_list prepare_errors = {};
    if (!loader_prepare_members(self, &prepare_errors))
        EXTEND(&self->edge_errors, prepare_errors);
    if (primary) {
        struct compile_error_list link_errors = {};
        if (!loader_link_locals(self, manifest, &link_errors))
            EXTEND(&self->edge_errors, link_errors);
    }
    if (primary && data_module.some) {
        struct compile_error_list data_errors = {};
        if (!loader_load_data_packages(self, data_module.value, target, manifest, &data_errors))
            EXTEND(&self->edge_errors, data_errors);
    }
    struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option imports =
        loader_admission_scopes(self);
    struct ast_component_list_ast_component_option_pair_list_option selected = {};
    if (target.some) {
        // The builds of a widget, a live activity and a watch app keep both arms.
        struct size_size_pair_set whole = loader_reached(self, scopes_of(&imports), false, names).second;
        selected = loader_selected_components(self, target.value, whole, manifest_started_actions(manifest));
    }
    // The whole program needs the declarations of every arm.
    struct slice_option judged = (target.some && !selected.some) ? target : (struct slice_option){};
    struct slice_syntax_span_map written = loader_calls(self, &imports, primary, names, clipboard, judged);
    struct slice_syntax_span_map_option run = {};
    if (selected.some) {
        loader_exchange(self, &selected.value);
        run.some = true;
        run.value = loader_calls(self, &imports, primary, names, clipboard, target);
        loader_exchange(self, &selected.value);
    }
    self->imports = imports;
    self->keep_going = false;
    EACH (error, self->edge_errors) {
        if (!error->file.some)
            *error = sources_sources_resolve(&self->sources, *error);
    }
    return (struct entry_calls){written, run};
}

// The package calls that the entry's components reach, with the declarations of the views and
// of the clipboard writer that they use loaded. A `target` judges the images too.
// preflight.rs:876-973
struct slice_syntax_span_map loader_calls(
    struct loader *self,
    struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option *imports, bool primary,
    struct slice_list names, bool clipboard, struct slice_option target) {
    struct size_size_pair_set_size_size_pair_set_pair reach =
        loader_reached(self, scopes_of(imports), primary, names);
    struct slice_syntax_span_map tags = {};
    struct body_lookup lookup = {.loader = self, .imports = imports};
    EACH (pair, reach.second) {
        size_t unit = pair->first;
        size_t index = pair->second;
        struct ast_node_ref_list nodes = ast_node_walk(self->units.at[unit].file.components.at[index].view);
        EACH (node_ref, nodes) {
            const struct ast_node *node = *node_ref;
            if (node->kind != AST_NODE_ELEMENT)
                continue;
            struct slice tag = node->element.tag;
            struct slice view = preflight_scoped(scopes_of(imports), unit, SCOPE_KIND_COMPONENT, tag);
            // `map` has no hyphen, and is the package's view only with its `use`.
            if (native_is_module_tag(tag) || slice_package_view_map_has(self->sources.views, view)) {
                bool fresh = false;
                struct syntax_span *at = slice_syntax_span_map_entry(&tags, view, &fresh);
                if (fresh)
                    *at = node->element.span;
            }
            if (!primary || !slice_is(tag, "image"))
                continue;
            const struct expr *src = FIRST(node->element.positional);
            if (!src)
                continue;
            if (target.some && slice_is(target.value, "android")) {
                preflight_check_android_image(src, &self->edge_errors);
            } else if (target.some && slice_is(target.value, "ios")
                       && preflight_refused_image_data_url(unit, src, scopes_of(imports), function_body,
                                                           &lookup)) {
                PUSH(&self->edge_errors,
                     helpers_name_error(
                         TEXT("ios-image-data-url"),
                         TEXT("iOS cannot load this image data URL. For SVG, bind `d` and `fill` on a `path` "
                              "inside an inline `svg`. For raster images, use a PNG asset."),
                         expr_span(src)));
            }
        }
    }
    size_t before = self->units.count;
    struct slice_set tag_names = {};
    EACH (tag, tags)
        slice_set_add(&tag_names, tag->key);
    struct compile_error_list view_errors = {};
    if (!loader_load_view_packages(self, tag_names, &view_errors))
        EXTEND(&self->edge_errors, view_errors);
    if (self->units.count != before)
        *imports = loader_admission_scopes(self);
    struct slice_syntax_span_map_bool_pair ops =
        loader_operations(self, scopes_of(imports), reach.first, reach.second, clipboard);
    struct slice_syntax_span_map calls = ops.first;
    if (ops.second) {
        size_t before_writer = self->units.count;
        size_t unit = 0;
        struct compile_error_list writer_errors = {};
        if (loader_load_clipboard_writer(self, &unit, &writer_errors)) {
            if (self->units.count != before_writer) {
                *imports = loader_admission_scopes(self);
                calls = loader_operations(self, scopes_of(imports), reach.first, reach.second, false).first;
            }
            if (imports->some) {
                const struct slice *name = scope_kind_slice_pair_slice_map_get(
                    imports->value.first.at[unit],
                    (struct scope_kind_slice_pair){SCOPE_KIND_CALL, TEXT("writeText")});
                if (name) {
                    (void)slice_syntax_span_map_entry(&calls, *name, nullptr);
                } else {
                    PUSH(&self->edge_errors,
                         helpers_name_error(TEXT("contract-use-declaration"),
                                            TEXT("The installed clipboard declaration has no `writeText` "
                                                 "operation. Restore the SDK declaration."),
                                            (struct syntax_span){}));
                }
            }
        } else {
            EXTEND(&self->edge_errors, writer_errors);
        }
    }
    EACH (tag, tags) {
        bool fresh = false;
        struct syntax_span *at = slice_syntax_span_map_entry(&calls, tag->key, &fresh);
        if (fresh)
            *at = tag->value;
    }
    EACH (view, self->sources.views) {
        if (slice_set_has(self->sources.linked_locals, view->value.package))
            (void)slice_syntax_span_map_entry(&calls, view->value.tag, nullptr);
    }
    return calls;
}

// preflight.rs:976-986
bool loader_load_implicit_clipboard(struct loader *self, struct compile_error_list *error) {
    struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option imports = {};
    if (self->units.count > 1) {
        if (!loader_import_scopes(self, &imports.value, error))
            return false;
        imports.some = true;
    }
    struct size_size_pair_set_size_size_pair_set_pair reach =
        loader_reached(self, scopes_of(&imports), true, (struct slice_list){});
    struct slice_syntax_span_map_bool_pair ops =
        loader_operations(self, scopes_of(&imports), reach.first, reach.second, true);
    if (ops.second) {
        size_t unit = 0;
        if (!loader_load_clipboard_writer(self, &unit, error))
            return false;
    }
    return true;
}
