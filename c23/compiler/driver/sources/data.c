// contract/cli/src/sources/data.rs
#include "../driver.h"
#include "ts-source.h"

static bool loader_load_packages(struct loader *self, struct slice_slice_pair_imported_names_map names,
                                 struct compile_error_list *error);

MAP(view_selected_map, struct slice, struct resolve_resolved, slice_order);

// What the declaration callback of `declared_with` reads: the loader, the app, whether the declaration
// boundary bounds resolution, and the interfaces it selects, by package name.
struct view_selection {
    struct loader *self;
    struct slice app;
    bool bounded;
    struct view_selected_map *selected;
};

static struct active_policy *loader_policy(struct loader *self) {
    return self->cx->policy.some ? &self->cx->policy.value : nullptr;
}

// Keeps the consulted paths that lie inside the app, so that installing a declared dependency invalidates,
// while manifests of unadmitted non-Exact packages hoisted outside the app directory are dropped.
static void keep_in_app(struct slice app, struct slice_list consulted, struct slice_list *out) {
    EACH (path, consulted)
        if (path_starts_with(*path, app))
            PUSH(out, *path);
}

static struct slice_json_pair_option view_refused(struct view_selection *view, struct slice_list consulted) {
    keep_in_app(view->app, consulted, &view->self->sources.consulted);
    return (struct slice_json_pair_option){};
}

// data.rs:176-210, the closure given to `declared_with`: resolves one view interface and reads its
// `exact.json`, or refuses it.
static struct slice_json_pair_option view_declaration(void *context, struct slice name) {
    struct view_selection *view = context;
    struct loader *self = view->self;
    struct slice_list consulted = {};
    struct resolve_resolved resolved = {};
    struct slice_slice_pair failure = {};
    if (!resolve_view_in(loader_policy(self), name, view->app, &consulted, view->bounded, &resolved,
                         &failure))
        return view_refused(view, consulted);
    if (resolved.origin.kind != RESOLVE_ORIGIN_PACKAGE)
        return view_refused(view, consulted);
    struct slice root = resolved.origin.package.root;
    struct slice_option file_name = path_file_name(resolved.key);
    if (!file_name.some || !slice_is(file_name.value, "exact.json"))
        return view_refused(view, consulted);
    struct slice text = {};
    struct file_error read_error = {};
    if (!declaration_files_read(&self->declaration_files, &resolved, view->app, &text, &read_error))
        return view_refused(view, consulted);
    struct json decoded = {};
    struct slice parse_error = {};
    if (!json_parse(text, &decoded, &parse_error))
        return view_refused(view, consulted);
    struct slice_json_pair declaration = {root, decoded};
    EXTEND(&self->sources.consulted, consulted);
    view_selected_map_put(view->selected, name, resolved);
    return (struct slice_json_pair_option){true, declaration};
}

// data.rs:28-43
struct slice_set loader_data_sources_from(const struct loader *self, struct file_ref_summary_list summaries) {
    struct slice_set sources = {};
    EACH (summary, summaries) {
        size_t index = (size_t)(summary - summaries.at);
        EACH (name, summary->sources)
            if (!loader_names_module(self, index, *name))
                slice_set_add(&sources, *name);
    }
    return sources;
}

// data.rs:56-69
bool loader_names_module(const struct loader *self, size_t index, struct slice name) {
    const struct sources_unit *unit = &self->units.at[index];
    EACH (m, unit->file.modules)
        if (slice_equal(m->name, name))
            return true;
    for (uint32_t i = 0; i < unit->file.uses.count && i < unit->targets.count; i++) {
        size_t target = unit->targets.at[i];
        EACH (n, unit->file.uses.at[i].names)
            if (slice_equal(use_name_local(n), name) && loader_names_module(self, target, n->name))
                return true;
    }
    return false;
}

// data.rs:73-95
bool loader_load_data_packages(struct loader *self, struct slice module, struct slice_option target,
                               const struct manifest *manifest, struct compile_error_list *error) {
    struct slice_option parent = path_parent(module);
    struct slice directory = parent.some ? parent.value : self->app_root;
    struct fetch_grants grants = self->sources.fetch_grants ? *self->sources.fetch_grants : (struct fetch_grants){};
    self->sources.fetch_grants = nullptr;
    if (!manifest && self->sources.manifest.some)
        manifest = &self->sources.manifest.value;
    struct slice_slice_pair_imported_names_map names = {};
    bool imported_ok = data_imported(module, directory, &grants, target, self, manifest, &names, error);
    self->sources.fetch_grants = grants.lines.count ? BOX(grants) : nullptr;
    if (!imported_ok)
        return false;
    struct compile_error_option refused = {};
    if (target.some)
        refused = data_refused_on(target.value, names);
    if (refused.some) {
        *error = LIST_OF(struct compile_error_list, refused.value);
        return false;
    }
    return loader_load_packages(self, names, error);
}

// data.rs:99-121
bool loader_link_locals(struct loader *self, const struct manifest *manifest,
                        struct compile_error_list *error) {
    struct slice_list locals = manifest_linked_locals(manifest);
    EACH (id, locals)
        slice_set_add(&self->sources.linked_locals, *id);
    struct slice_slice_pair_imported_names_map roots = {};
    EACH (id, self->sources.linked_locals)
        slice_slice_pair_imported_names_map_put(&roots, (struct slice_slice_pair){self->app_root, *id},
                                                (struct imported_names){.all = true});
    return loader_load_packages(self, roots, error);
}

// data.rs:123-155
bool loader_load_implicit_packages(struct loader *self, struct compile_error_list *error) {
    if (self->sources.manifest.some)
        return true;
    bool clipboard = false;
    struct slice_option file_name = path_file_name(self->root_given);
    if (file_name.some && slice_is(file_name.value, "app.contract")) {
        struct manifest_u8_list_pair read = {};
        struct slice read_error = {};
        if (manifest_read_with_source_in(self->app_root, loader_policy(self), &read, &read_error)) {
            if (!loader_link_locals(self, &read.first, error))
                return false;
            clipboard = preflight_lists_package(&read.first, TEXT("@exact/clipboard"));
            self->sources.manifest = (struct manifest_option){true, read.first};
            self->sources.manifest_bytes = read.second;
        }
        struct slice_option module = data_ts_file(path_join(self->app_root, TEXT("app")));
        if (module.some
            && !loader_load_data_packages(self, module.value, (struct slice_option){}, nullptr, error))
            return false;
    }
    struct slice_set tags = {};
    EACH (unit, self->units)
        EACH (tag, native_module_tags(&unit->file))
            slice_set_add(&tags, tag->first);
    if (!loader_load_view_packages(self, tags, error))
        return false;
    if (clipboard && !loader_load_implicit_clipboard(self, error))
        return false;
    return true;
}

// data.rs:240-245: whether the app pins the package `name` itself.
static bool loader_pins_package(struct loader *self, struct slice name) {
    EACH (origin, self->sources.origins)
        if (origin->kind == RESOLVE_ORIGIN_PINNED && slice_equal(origin->pinned, name))
            return true;
    return false;
}

// data.rs:157-264
bool loader_load_view_packages(struct loader *self, struct slice_set tags, struct compile_error_list *error) {
    if (!tags.count) {
        bool any_tags = false;
        EACH (unit, self->units)
            any_tags = any_tags || native_module_tags(&unit->file).count > 0;
        if (!any_tags)
            return true;
    }
    struct slice app = self->app_root;
    bool bounded = self->declaration_files.boundary.some;
    struct slice_list deps = package_views_own_dependencies(app, loader_policy(self), bounded);
    if (!deps.count)
        return true;
    struct view_selected_map selected = {};
    struct view_selection context = {self, app, bounded, &selected};
    struct slice_package_view_map views = {};
    struct declaration_error views_error = {};
    if (!package_views_declared_with(deps, view_declaration, &context, &views, &views_error)) {
        *error = LIST_OF(struct compile_error_list,
                         helpers_name_error(views_error.id, views_error.message, (struct syntax_span){}));
        return false;
    }
    EACH (entry, views) {
        struct package_view *prior = slice_package_view_map_get(self->sources.views, entry->key);
        if (prior) {
            struct slice message =
                format("`{}` is declared by {} and {}", entry->key, prior->package, entry->value.package);
            *error = LIST_OF(struct compile_error_list,
                             helpers_name_error(TEXT("bake-view-twice"), message, (struct syntax_span){}));
            return false;
        }
        slice_package_view_map_put(&self->sources.views, entry->key, entry->value);
    }
    struct slice_set packages = {};
    EACH (entry, self->sources.views)
        if (slice_set_has(tags, entry->value.tag))
            slice_set_add(&packages, entry->value.package);
    bool selected_any = false;
    EACH (name, packages) {
        struct resolve_resolved resolved = {};
        if (!view_selected_map_remove(&selected, *name, &resolved))
            continue;
        selected_any = true;
        size_t depth = self->active.count;
        struct unit_compile_error_list_result linked = {};
        if (loader_pins_package(self, *name)) {
            struct slice message =
                format("`{}` selects both a pinned module and a view interface; use a single "
                       "workspace declaration for the operations and view.",
                       *name);
            linked.error =
                LIST_OF(struct compile_error_list, helpers_name_error(TEXT("contract-use-declaration"),
                                                                      message, (struct syntax_span){}));
        } else {
            struct package_step step = package_step_view(*name);
            struct compile_error_list load_error = {};
            bool loaded = loader_load_package(self, resolved, *name, nullptr, step, &load_error);
            linked.ok = loaded;
            if (!loaded)
                linked.error = load_error;
        }
        if (!loader_kept(self, depth, linked, error))
            return false;
    }
    if (selected_any) {
        struct slice manifest = path_join(app, TEXT("package.json"));
        bool listed = false;
        EACH (path, self->sources.consulted)
            listed = listed || path_same(*path, manifest);
        if (!listed)
            PUSH(&self->sources.consulted, manifest);
    }
    return true;
}

// data.rs:301-311: whether the package `name` is an Exact declaration beyond the importer's own manifest.
static bool loader_beyond_exact_json(struct loader *self, struct slice name, struct slice directory) {
    struct slice_list ignored = {};
    struct resolve_resolved beyond = {};
    struct slice_slice_pair ignored_error = {};
    struct resolve_origin app = {.kind = RESOLVE_ORIGIN_APP};
    if (!resolve_within_in(loader_policy(self), name, directory, &app, self->app_root, &ignored, false,
                           &beyond, &ignored_error))
        return false;
    struct slice_option file_name = path_file_name(beyond.key);
    return file_name.some && slice_is(file_name.value, "exact.json");
}

// Records the refusal `failure` of a package that a `use` did not load, as `kept` does.
static bool loader_kept_name_error(struct loader *self, size_t depth, struct slice_slice_pair failure,
                                   struct compile_error_list *error) {
    struct unit_compile_error_list_result refused = {};
    refused.error = LIST_OF(struct compile_error_list,
                            helpers_name_error(failure.first, failure.second, syntax_span_at(1, 0, 0, 0)));
    return loader_kept(self, depth, refused, error);
}

// The order of the Rust keys `(PathBuf, String)`: the directory by its components, then the name.
static int loader_import_order(const void *a, const void *b) {
    const struct slice_slice_pair_imported_names_map_entry *x = a;
    const struct slice_slice_pair_imported_names_map_entry *y = b;
    int order = path_order(x->key.first, y->key.first);
    return order ? order : slice_order(&x->key.second, &y->key.second);
}

// data.rs:267-330
// Each bare specifier resolves from the directory of the file importing it.
static bool loader_load_packages(struct loader *self, struct slice_slice_pair_imported_names_map names,
                                 struct compile_error_list *error) {
    struct slice app_root = self->app_root;
    struct resolve_origin app = {.kind = RESOLVE_ORIGIN_APP};
    struct slice_slice_pair_imported_names_map sorted = COPY(names);
    SORT(&sorted, loader_import_order);
    EACH (entry, sorted) {
        struct slice directory = entry->key.first;
        struct slice name = entry->key.second;
        size_t depth = self->active.count;
        struct slice_list consulted = {};
        struct resolve_resolved resolved = {};
        struct slice_slice_pair failure = {};
        bool bounded = self->declaration_files.boundary.some;
        if (!resolve_within_in(loader_policy(self), name, directory, &app, app_root, &consulted, bounded,
                               &resolved, &failure)) {
            bool refused = slice_starts(name, TEXT("local/"))
                           || slice_in(failure.first, "contract-use-standard-unavailable",
                                       "contract-use-package-outside")
                           || (slice_is(failure.first, "contract-use-package")
                               && loader_beyond_exact_json(self, name, directory));
            if (refused && !loader_kept_name_error(self, depth, failure, error))
                return false;
            continue;
        }
        EXTEND(&self->sources.consulted, consulted);
        struct slice_option relative = module_targets_relative_source_root(app_root, directory);
        struct slice within = relative.some ? module_targets_portable_path(relative.value) : (struct slice){};
        struct package_step step = package_step_data(name, within);
        struct compile_error_list load_error = {};
        bool loaded = loader_load_package(self, resolved, name, &entry->value, step, &load_error);
        struct unit_compile_error_list_result linked = {.ok = loaded};
        if (!loaded)
            linked.error = load_error;
        if (!loader_kept(self, depth, linked, error))
            return false;
    }
    return true;
}
