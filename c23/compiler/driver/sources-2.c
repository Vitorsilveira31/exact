// contract/cli/src/sources.rs
#include "driver.h"

static bool loader_link_use(struct loader *self, const struct use_decl *u, struct slice dir,
                            const struct resolve_origin *from, size_t index,
                            struct compile_error_list *error);

// sources.rs:759-831
// A loader of the root `src`, the file `first` names, canonically `root_key`.
struct loader loader_new(struct compile_cx *cx, struct slice app_root, struct slice path, struct slice first,
                         struct slice src, struct slice root_key) {
    struct file_load file_load = cx->cache ? session_cache_file_load(cx->cache) : (struct file_load){};
    bool hostless = cx->hostless && !cx->page_target.some;
    return (struct loader){
        .cx = cx,
        .file_load = file_load,
        .app_root = app_root,
        .manifest_root = app_root,
        .root_given = path,
        .sources =
            {
                .allow_web_options = false,
                .hostless = hostless,
                .watch_entry = false,
                .paths = LIST_OF(struct slice_list, first),
                .origins =
                    LIST_OF(struct resolve_origin_list, (struct resolve_origin){.kind = RESOLVE_ORIGIN_APP}),
                .digests = LIST_OF(struct slice_list, load_digest(src)),
                .homes = {},
                .texts = LIST_OF(struct slice_list, src),
                .manifest = {},
                .fetch_grants = nullptr,
                .manifest_bytes = {},
                .api_bases = {},
                .package_admission = {},
                .linked_locals = {},
                .used_elsewhere = {},
                .platform = {},
                .absent_package_designs = {},
                .endorsed = {},
                .admission_importer = {},
                .admission_root = {},
                .admitted_watch = nullptr,
                .selected = nullptr,
                .entry_names = {},
                .views = {},
                .app_design_source = {},
                .imports = {},
                .member_owners = {},
                .packages = {},
                .consulted = {},
                .motion = {},
                .var_fallbacks = {},
            },
        .active = LIST_OF(struct slice_list, root_key),
        .units = {},
        .cache = {},
        .fixes = {},
        .proposed = {},
        .declared = {},
        .motion = {},
        .vars = {},
        .refused = {},
        .keep_going = false,
        .edge_errors = {},
        .declaration_diagnostics = {},
        .declaration_files = {},
        .leaves_out_calls = false,
        .package_metadata = {},
        .imports = {},
        .package_paths = {},
    };
}

// sources.rs:837-857
// `link`'s result for one line: refused, unless the loader keeps going, when the active stack is
// put back as it was before the line, and a source read with no unit gets an empty one, so a
// unit's index stays its source id.
bool loader_kept(struct loader *self, size_t depth, struct unit_compile_error_list_result linked,
                 struct compile_error_list *error) {
    if (linked.ok)
        return true;
    if (!self->keep_going) {
        *error = linked.error;
        return false;
    }
    EXTEND(&self->edge_errors, linked.error);
    if (depth < self->active.count)
        self->active.count = depth;
    while (self->units.count < self->sources.paths.count)
        PUSH(&self->units, (struct sources_unit){});
    return true;
}

// Refuses what a partial parse refused, in the order the parser reported it.
static void loader_refuse_partial(struct loader *self, struct partial partial, uint32_t source_id) {
    EACH (e, partial.errors)
        PUSH(&self->refused.errors,
             sources_sources_resolve(&self->sources, compile_error_from_syntax_error(*e)));
    EACH (h, partial.hidden)
        PUSH(&self->refused.hidden, ((struct u32_hidden_pair){source_id, *h}));
}

// sources.rs:862-960
// Parse `src` as unit `source_id`, then every file its uses name, depth first: the order today's
// merge put declarations in.
bool loader_load_source(struct loader *self, struct slice path, struct slice src, uint32_t source_id,
                        struct compile_error_list *error) {
    // Every syntax refusal in this file, not only its first; what parsed
    // is still loaded and checked, unless the file's declarations
    // cannot be told apart.
    struct ast_file file = {};
    struct file_ref_summary *cached_summary = nullptr;
    struct ast_file_file_ref_summary_shared_pair_partial_result_option cached =
        compile_cx_try_parse_cached(self->cx, &self->file_load, path, src, source_id);
    struct partial partial = {};
    bool refused = false;
    if (cached.some && cached.value.ok) {
        file = cached.value.value.first;
        cached_summary = cached.value.value.second;
    } else if (cached.some) {
        partial = cached.value.error;
        refused = true;
    } else if (!parser_parse_source_partial_raw(src, source_id, &file, &partial)) {
        refused = true;
    }
    if (refused) {
        loader_refuse_partial(self, partial, source_id);
        if (!partial.file) {
            self->refused.whole = true;
            *error = (struct compile_error_list){};
            return false;
        }
        file = *partial.file;
    }
    // Each component's identity, its file relative to its root and its
    // name (LLP 1121 D15): what its params are named by.
    const struct resolve_origin *origin = &self->sources.origins.at[source_id];
    struct slice_slice_slice_pair_option_pair_option found =
        home_named_home(path, origin, self->app_root, self->declaration_files.boundary.some);
    if (!found.some && source_id == 0) {
        struct slice_option linked = home_linked_home(self->root_given, origin, self->app_root);
        if (linked.some)
            found = (struct slice_slice_slice_pair_option_pair_option){true, {linked.value, {}}};
    }
    if (!found.some) {
        // `link` refuses it at the `use` first; this is the backstop.
        struct syntax_span span = syntax_span_at(0, 0, 0, source_id);
        struct slice name = origin->kind == RESOLVE_ORIGIN_PACKAGE ? origin->package.name : (struct slice){};
        *error = LIST_OF(struct compile_error_list,
                         helpers_name_error(SOURCES_UNNAMED, sources_unnamed(name), span));
        return false;
    }
    struct slice home = found.value.first;
    // A package's components know their package, whose `assets/` a literal icon default
    // reads (stage 13): the named package their identity names, vendored ones included.
    struct slice_option package = {};
    struct slice_option root = {};
    if (found.value.second.some) {
        package = (struct slice_option){true, found.value.second.value.first};
        root = (struct slice_option){true, found.value.second.value.second};
    }
    EACH (c, file.components) {
        c->params.identity = (struct slice_option){true, format("{}#{}", home, c->name)};
        c->params.package = package;
        c->params.root = root;
    }
    struct slice_option_list *homes = &self->sources.homes;
    while (homes->count <= source_id)
        PUSH(homes, (struct slice_option){});
    homes->at[source_id] = (struct slice_option){true, home};
    struct analyze_error route_error = {};
    if (!analyze_check_routes_root(&file, self->active.count == 1, &route_error)) {
        if (!self->keep_going) {
            *error = LIST_OF(struct compile_error_list, compile_error_from_analyze_error(route_error));
            return false;
        }
        PUSH(&self->edge_errors, compile_error_from_analyze_error(route_error));
    }
    PUSH(&self->units, ((struct sources_unit){.file = file, .summary = cached_summary}));
    return loader_link(self, path, source_id, error);
}

// sources.rs:963-976
// Load each file unit `index`'s `use` lines name, depth first.
bool loader_link(struct loader *self, struct slice path, size_t index, struct compile_error_list *error) {
    struct use_decl_list uses = TAKE(&self->units.at[index].file.uses);
    struct slice_option parent = path_parent(path);
    struct slice dir = parent.some ? parent.value : (struct slice){};
    struct resolve_origin from = resolve_origin_clone(&self->sources.origins.at[index]);
    EACH (u, uses) {
        size_t depth = self->active.count;
        struct compile_error_list link_error = {};
        bool linked = loader_link_use(self, u, dir, &from, index, &link_error);
        if (linked)
            PUSH(&self->units.at[index].file.uses, *u);
        struct unit_compile_error_list_result result = {.ok = linked};
        if (!linked)
            result.error = link_error;
        TRY(loader_kept(self, depth, result, error));
    }
    return loader_link_members(self, path, index, error);
}

// sources.rs:978-1038
// Load the file unit `index`'s `use` line `u` names.
static bool loader_link_use(struct loader *self, const struct use_decl *u, struct slice dir,
                            const struct resolve_origin *from, size_t index,
                            struct compile_error_list *error) {
    struct platform_selected selected = {};
    TRY(loader_select(self, u, dir, from, &selected, error));
    if (selected.resolved.origin.kind == RESOLVE_ORIGIN_PACKAGE) {
        struct slice name = selected.resolved.origin.package.name;
        if (!home_named_home(selected.resolved.key, &selected.resolved.origin, self->app_root,
                             self->declaration_files.boundary.some)
                 .some) {
            struct slice message = format("{}: {}", helpers_described(u), sources_unnamed(name));
            *error = LIST_OF(struct compile_error_list, helpers_use_error(SOURCES_UNNAMED, message, u));
            return false;
        }
        const struct resolve_origin *origin = &selected.resolved.origin;
        struct sources_package package = {origin->package.name, origin->package.version, origin->package.root,
                                          origin->package.manifest};
        bool known = false;
        EACH (p, self->sources.packages)
            known = known || sources_package_equal(p, &package);
        if (!known)
            PUSH(&self->sources.packages, package);
    }
    if (slice_list_has(self->active, selected.resolved.key)) {
        for (uint32_t i = 0; i < self->sources.paths.count; i++) {
            if (!slice_equal(self->sources.paths.at[i], selected.resolved.key))
                continue;
            if (loader_declaration_shapes(self, index, i, u)) {
                PUSH(&self->units.at[index].targets, i);
                return true;
            }
            break;
        }
    }
    struct package_step step = package_step_source(selected.specifier);
    size_t used = 0;
    TRY(loader_load_resolved(self, selected.resolved, step, helpers_described(u), u->span, &used, error));
    TRY(loader_check_selected(self, u, index, used, selected.interface, error));
    if (!loader_declaration_shapes(self, index, used, u))
        EACH (m, self->units.at[used].file.modules)
            m->view_only = false;
    PUSH(&self->units.at[index].targets, used);
    return true;
}

// sources.rs:1044-1051
// @ref LLP 1153 D6 — `file`'s style rows with each `var()` that names a
// token written as the name, before a motion token is written in or a
// keyframes name is scoped; a row naming none is refused beside the
// syntax's refusals, and dropped.
void loader_vars(struct loader *self, struct ast_file *file) {
    if (!self->vars.some)
        return;
    struct rewritten found = var_tokens_rewrite_rows(file, &self->vars.value);
    EACH (e, found.refused)
        PUSH(&self->refused.errors,
             sources_sources_resolve(&self->sources, compile_error_from_lower_error(*e)));
    EXTEND(&self->sources.var_fallbacks, found.fallbacks);
}
