// contract/cli/src/sources.rs
#include "driver.h"

static bool loader_load_inputs(struct loader *self, struct compile_error_list *error);
static struct json_option sources_read_design_manifest(struct slice dir);
static struct slice_option sources_design_path_from(const struct compile_cx *cx, struct slice root,
                                                    const struct json *manifest);
static bool sources_code_beside_manifest(struct slice root, const struct json *manifest);

// The errors of `lower`, as compile errors.
static struct compile_error_list loader_compile_errors(struct lower_error_list errors) {
    struct compile_error_list out = {};
    EACH (error, errors)
        PUSH(&out, compile_error_from_lower_error(*error));
    return out;
}

// The errors with the file of each that names none, resolved against `sources`.
static struct compile_error_list loader_resolve_all(const struct sources_sources *sources,
                                                    struct compile_error_list all) {
    EACH (error, all)
        *error = sources_sources_resolve(sources, *error);
    return all;
}

// The file of the span, as a `Loader`'s refusals show it.
static struct slice loader_shown_span(void *context, struct syntax_span span) {
    return loader_shown(context, span.source_id);
}

// The tokens and refusals of one design's params that are not Contract's.
static void loader_design_tokens(const struct design_source *design, struct param_token_list *tokens,
                                 struct lower_error_list *errors) {
    struct param_token_list_lower_error_list_pair found = params_design_tokens(design);
    EXTEND(tokens, found.first);
    EXTEND(errors, found.second);
}

// What finishing a program needs from its loader and its scope.
struct loader_finish_context {
    struct loader *loader;
    struct owned_list owned;
    struct syntax_scope_scope_list scopes;
    bool dial_words, provider;
    const struct json *manifest;
    struct slice_option target;
};

// The passes that finish a merged or selected program, in order.
static bool loader_finish_program(const struct loader_finish_context *context, struct ast_file *file,
                                  bool normalized, struct syntax_error refusal,
                                  struct compile_error_list *error) {
    if (!normalized) {
        *error = LIST_OF(struct compile_error_list, compile_error_from_syntax_error(refusal));
        return false;
    }
    struct lower_error_list escaped = rewrite_escaped(file, context->owned);
    if (escaped.count) {
        *error = loader_compile_errors(escaped);
        return false;
    }
    TRY(dials_expand(file, context->scopes, context->dial_words, error));
    TRY(share_name_sends(file, loader_shown_span, context->loader, error));
    TRY(modules_desugar(file, context->scopes, context->provider, error));
    TRY(modules_service_types(file, context->manifest, error));
    return modules_programs(file, context->manifest, context->target, error);
}

// sources.rs:135-137
struct slice_list sources_sources_paths(const struct sources_sources *self) {
    return self->paths;
}

// sources.rs:193-195
struct slice sources_sources_path(const struct sources_sources *self, struct syntax_span span) {
    return self->paths.at[span.source_id];
}

// sources.rs:196-208
struct compile_error sources_sources_resolve(const struct sources_sources *self, struct compile_error error) {
    // An error or a related location that already names its file is in no source of this
    // graph, such as a TypeScript module.
    if (!error.file.some)
        error.file = (struct slice_option){true, sources_sources_path(self, error.span)};
    EACH (related, error.related)
        if (!related->file.some)
            related->file = (struct slice_option){true, sources_sources_path(self, related->span)};
    return error;
}

// sources.rs:238-245
bool sources_load(struct slice path, struct slice src, struct slice app_root,
                  struct ast_file_sources_sources_pair *out, struct compile_error_list *error) {
    struct compile_cx cx = {};
    struct refused_refused refused = {};
    struct ast_file_compile_error_list_result_sources_sources_pair loaded =
        load_partial_with_sources(&cx, path, src, app_root, &refused);
    out->second = loaded.second;
    return refused_refused_join_ast_file(&refused, loaded.first, &out->first, error);
}

// sources.rs:271-276
void loader_observe_paths(struct loader *self) {
    // Preflight can refuse a file before lowering. Keep the same text, including unsaved edits.
    if (self->cx->diagnostic_sources.some) {
        struct slice_list paths = self->sources.paths;
        struct slice_list texts = self->sources.texts;
        for (uint32_t i = 0; i < paths.count && i < texts.count; i++)
            slice_slice_map_put(&self->cx->diagnostic_sources.value, paths.at[i], texts.at[i]);
    }
    if (self->cx->observed_paths) {
        EXTEND(self->cx->observed_paths, self->sources.paths);
        EXTEND(self->cx->observed_paths, self->sources.consulted);
    }
}

// sources.rs:278-282
static bool loader_load_inputs(struct loader *self, struct compile_error_list *error) {
    TRY(loader_load_implicit_packages(self, error));
    TRY(loader_load_api_bases(self, error));
    return loader_load_static_data(self, error);
}

// sources.rs:285-450
bool loader_finish(struct loader *self, struct slice path, struct unit_compile_error_list_result authored,
                   struct ast_file *out, struct compile_error_list *error) {
    if (!authored.ok) {
        *error = loader_resolve_all(&self->sources, authored.error);
        return false;
    }
    struct compile_error_list failed = {};
    if (!loader_load_inputs(self, &failed)) {
        *error = loader_resolve_all(&self->sources, failed);
        return false;
    }
    struct sources_unit_ref_list units = {};
    for (uint32_t i = 0; i < self->units.count; i++)
        PUSH(&units, &self->units.at[i]);
    TRY(loader_check_collection_count(self, units, error));

    // Each component's `param.` names, as their tokens (LLP 1121 D15), before anything reads a row.
    struct compile_error_list params_refused = {};
    struct owned_list owned = {};
    for (uint32_t i = 0; i < self->units.count; i++) {
        struct ast_file *file = &self->units.at[i].file;
        EXTEND(&owned, rewrite_owned(file));
        EXTEND(&params_refused, loader_compile_errors(rewrite(file)));
        // Read by a row, before a motion param is written into it.
        EXTEND(&params_refused, loader_compile_errors(rewrite_unused(file)));
    }
    struct param_token_list params = {};
    for (uint32_t i = 0; i < self->units.count; i++)
        EXTEND(&params, params_tokens(&self->units.at[i].file));
    EXTEND(&params_refused, loader_compile_errors(params_collisions(params)));
    if (params_refused.count) {
        *error = loader_resolve_all(&self->sources, params_refused);
        return false;
    }

    // The design, read before scoping: its motion tokens, and the params of those kinds, are
    // written into the views first (`contract_lower::motion`).
    bool bindable = self->sources.manifest.some
                        ? sources_code_beside_manifest(path, &self->sources.manifest.value.json)
                        : sources_code_beside(path);
    struct design_source_option design = {};
    struct compile_error design_error = {};
    if (!sources_design(self->cx, path, &self->sources, bindable, &design, &design_error)) {
        *error = LIST_OF(struct compile_error_list, design_error);
        return false;
    }
    struct design_source_list package_designs = {};
    struct compile_error package_error = {};
    struct active_policy *policy = self->cx->policy.some ? &self->cx->policy.value : nullptr;
    if (!packages_designs(policy, &self->sources, bindable, self->cx->observed_paths, &package_designs,
                          &package_error)) {
        *error = LIST_OF(struct compile_error_list, package_error);
        return false;
    }

    // The design's components that aren't Contract, and its packages' designs' (stage 12 B1),
    // named and checked as Contract params are (D15).
    if (design.some || package_designs.count) {
        struct param_token_list designed = {};
        struct lower_error_list refused = {};
        if (design.some)
            loader_design_tokens(&design.value, &designed, &refused);
        EACH (package, package_designs)
            loader_design_tokens(package, &designed, &refused);
        struct param_token_list all = {};
        EXTEND(&all, params);
        EXTEND(&all, designed);
        EXTEND(&refused, params_collisions(all));
        if (refused.count) {
            *error = loader_resolve_all(&self->sources, loader_compile_errors(refused));
            return false;
        }
    }
    struct slice_list identities = {};
    for (uint32_t i = 0; i < self->units.count; i++)
        EXTEND(&identities, params_identities(&self->units.at[i].file));
    struct slice_option design_text = {};
    if (design.some)
        design_text = (struct slice_option){true, design.value.text};
    const struct theme_decl *theme = nullptr;
    if (self->units.count && self->units.at[0].file.theme.some)
        theme = &self->units.at[0].file.theme.value;
    struct slice_slice_pair_list_var_tokens_tokens_pair tokens =
        motion_tokens_and_var_tokens(design_text, package_designs, params, identities, theme);
    self->motion = tokens.first;
    struct var_tokens_tokens vars = tokens.second;
    for (uint32_t i = 0; i < self->units.count; i++)
        var_tokens_tokens_declare_elements(&vars, &self->units.at[i].file);
    self->vars = (struct var_tokens_tokens_option){true, vars};

    struct library_library library = library_read(&self->sources, self->app_root);
    struct ast_file_syntax_scope_scope_list_pair scoped = {};
    struct compile_error_list scope_errors = {};
    if (!loader_scope(self, dials_runtime(design_text), &scoped, &scope_errors)) {
        *error = loader_resolve_all(&self->sources, scope_errors);
        return false;
    }
    struct ast_file file = scoped.first;
    struct syntax_scope_scope_list scopes = scoped.second;
    if (self->vars.some) {
        struct rewritten inputs = var_tokens_rewrite_inputs(&file, &self->vars.value);
        if (inputs.refused.count) {
            *error = loader_resolve_all(&self->sources, loader_compile_errors(inputs.refused));
            return false;
        }
        EXTEND(&self->sources.var_fallbacks, inputs.fallbacks);
    }
    file.library = library.components;
    file.library_packages = library.packages;
    file.design = design;
    file.package_designs = package_designs;

    // A test without a target answers `exactPage().platform` as the web.
    struct slice_option select_target = self->cx->page_target;
    if (!select_target.some && self->cx->authored_test)
        select_target = (struct slice_option){true, TEXT("web")};
    const struct manifest *manifest = self->sources.manifest.some ? &self->sources.manifest.value : nullptr;
    struct slice_list started = manifest ? manifest_started_actions(manifest) : (struct slice_list){};
    struct ast_file_option selected = {};
    if (select_target.some)
        selected = platform_arms_select_platform(&file, select_target.value, PLATFORMS, started);
    bool dial_words = dials_named(self->sources.texts);

    // The children of a map become lists, in which an arm can no longer be left out.
    const struct package_view *map = sources_sources_map_view(&self->sources);
    if (map) {
        struct compile_error map_error = {};
        if (!package_views_map_children(map, &file, &map_error)) {
            *error = LIST_OF(struct compile_error_list, sources_sources_resolve(&self->sources, map_error));
            return false;
        }
        if (selected.some && !package_views_map_children(map, &selected.value, &map_error))
            selected = (struct ast_file_option){};
    }
    const struct json *manifest_json = manifest ? &manifest->json : nullptr;
    struct slice_option target = self->cx->page_target;
    bool provider = !self->cx->authored_test && target.some && slice_is(target.value, "android");
    struct loader_finish_context context = {self, owned, scopes, dial_words, provider, manifest_json, target};

    struct syntax_error refusal = {};
    bool normalized = normalize_vnext_normalize_merged(&file, &refusal);
    struct compile_error_list finish_errors = {};
    if (!loader_finish_program(&context, &file, normalized, refusal, &finish_errors)) {
        *error = loader_resolve_all(&self->sources, finish_errors);
        return false;
    }
    struct ast_file *selected_file = nullptr;
    if (selected.some) {
        struct ast_file chosen = selected.value;
        struct syntax_error chosen_refusal = {};
        bool chosen_normalized = normalize_vnext_normalize_selected(&chosen, &chosen_refusal);
        struct compile_error_list ignored = {};
        if (loader_finish_program(&context, &chosen, chosen_normalized, chosen_refusal, &ignored))
            selected_file = BOX(chosen);
    }
    sources_sources_select_map_layers(&self->sources, selected_file ? selected_file : &file);
    self->sources.selected = selected_file;
    self->sources.entry_names = TAKE(&scopes.at[0].names);
    *out = file;
    return true;
}

// sources.rs:457-459
struct slice sources_unnamed(struct slice package) {
    return format("the package `{}` is outside the app and its `package.json` has no `name`: a package "
                  "outside the app needs a name in its package.json",
                  package);
}

// sources.rs:468-472
struct slice_option sources_design_path_in(const struct compile_cx *cx, struct slice root) {
    struct slice_option dir = path_parent(root);
    if (!dir.some)
        return (struct slice_option){};
    struct json_option manifest = sources_read_design_manifest(dir.value);
    return sources_design_path_from(cx, root, manifest.some ? &manifest.value : nullptr);
}

// sources.rs:474-478
static struct json_option sources_read_design_manifest(struct slice dir) {
    struct slice text = {};
    struct file_error error = {};
    if (!file_read_text(path_join(dir, TEXT("app.json")), &text, &error))
        return (struct json_option){};
    struct json manifest = {};
    struct slice parse_error = {};
    if (!json_parse(text, &manifest, &parse_error))
        return (struct json_option){};
    return (struct json_option){true, manifest};
}

// sources.rs:480-493
static struct slice_option sources_design_path_from(const struct compile_cx *cx, struct slice root,
                                                    const struct json *manifest) {
    struct slice_option dir = path_parent(root);
    if (!dir.some)
        return (struct slice_option){};
    const struct json *forma = manifest ? json_get(manifest, TEXT("forma")) : nullptr;
    struct slice named = {};
    if (forma && json_is_text(forma, &named))
        return (struct slice_option){true, path_join(dir.value, named)};
    struct slice beside = path_join(dir.value, TEXT("app.forma"));
    struct slice_option name = path_file_name(root);
    bool app_contract = name.some && slice_is(name.value, "app.contract");
    if (app_contract && (path_is_file(beside) || compile_cx_has_design_overlay(cx, beside)))
        return (struct slice_option){true, beside};
    return (struct slice_option){};
}

// sources.rs:495-498
bool sources_read_design(const struct compile_cx *cx, struct slice path, struct slice *out,
                         struct file_error *error) {
    struct slice_option overlay = compile_cx_design_text(cx, path);
    if (overlay.some) {
        *out = overlay.value;
        return true;
    }
    return file_read_text(path, out, error);
}

// sources.rs:502-554
bool sources_design(const struct compile_cx *cx, struct slice root, struct sources_sources *sources,
                    bool bindable, struct design_source_option *out, struct compile_error *error) {
    root = cx->design_app.some ? cx->design_app.value : root;
    struct slice_option found = sources->manifest.some
                                    ? sources_design_path_from(cx, root, &sources->manifest.value.json)
                                    : sources_design_path_in(cx, root);
    if (!found.some) {
        *out = (struct design_source_option){};
        return true;
    }
    struct slice path = found.value;
    struct slice key = path;
    struct slice canonical = {};
    struct file_error canonical_error = {};
    if (path_canonical(path, &canonical, &canonical_error))
        key = canonical;
    struct slice text = {};
    struct file_error read_error = {};
    if (!sources_read_design(cx, path, &text, &read_error)) {
        *error = (struct compile_error){
            .pass = TEXT("use"),
            .id = TEXT("forma-unreadable"),
            .message = format("the app's design `{}`: {}", path, read_error.text),
            .file = {true, path},
        };
        return false;
    }
    sources->app_design_source = (struct size_option){true, sources->paths.count};
    PUSH(&sources->paths, path);
    PUSH(&sources->origins, (struct resolve_origin){.kind = RESOLVE_ORIGIN_APP});
    PUSH(&sources->digests, load_digest(text));
    PUSH(&sources->texts, text);

    struct slice home = {};
    struct slice_option relative = {};
    struct slice_option dir = path_parent(root);
    if (dir.some) {
        struct slice canonical_dir = dir.value;
        struct slice canonical_out = {};
        struct file_error dir_error = {};
        if (path_canonical(dir.value, &canonical_out, &dir_error))
            canonical_dir = canonical_out;
        relative = path_strip_prefix(key, canonical_dir);
    }
    if (relative.some) {
        home = slice_replace(relative.value, TEXT("\\"), TEXT("/"));
    } else {
        struct slice_option name = path_file_name(path);
        if (name.some)
            home = name.value;
    }
    uint32_t count = sources->paths.count;
    if (sources->homes.count > count)
        sources->homes.count = count;
    while (sources->homes.count < count)
        PUSH(&sources->homes, (struct slice_option){});
    sources->homes.at[count - 1] = (struct slice_option){true, home};

    struct design_source design = {
        .path = path,
        .home = home,
        .text = text,
        .source_id = count - 1,
        .bindable = bindable,
    };
    *out = (struct design_source_option){true, design};
    return true;
}

// sources.rs:561-567
bool sources_code_beside(struct slice root) {
    struct slice_option parent = path_parent(root);
    struct slice dir = parent.some ? parent.value : TEXT(".");
    if (path_is_file(path_join(dir, TEXT("app.ts"))) || path_is_file(path_join(dir, TEXT("data/Cargo.toml"))))
        return true;
    struct json_option manifest = sources_read_design_manifest(dir);
    return manifest.some && sources_code_beside_manifest(root, &manifest.value);
}

// Whether `manifest` declares a `key` that is an array or an object with some members.
static bool sources_declares(const struct json *manifest, struct slice key) {
    const struct json *value = json_get(manifest, key);
    if (!value)
        return false;
    struct json_list *array = json_is_array(value);
    if (array)
        return array->count > 0;
    struct slice_json_map *object = json_is_object(value);
    return object && object->count > 0;
}

// sources.rs:569-580
static bool sources_code_beside_manifest(struct slice root, const struct json *manifest) {
    struct slice_option parent = path_parent(root);
    struct slice dir = parent.some ? parent.value : TEXT(".");
    return path_is_file(path_join(dir, TEXT("app.ts")))
           || path_is_file(path_join(dir, TEXT("data/Cargo.toml")))
           || sources_declares(manifest, TEXT("modules")) || sources_declares(manifest, TEXT("hatches"));
}
