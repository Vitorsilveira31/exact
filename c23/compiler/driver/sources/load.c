// contract/cli/src/sources/load.rs
#include "../driver.h"

static struct slice load_public_declaration(struct slice message, struct slice key,
                                            const struct resolve_origin *origin, struct slice app_root);

// A path list's `contains`, by path equality.
static bool path_list_has(struct slice_list list, struct slice path) {
    EACH (item, list)
        if (path_same(*item, path))
            return true;
    return false;
}

// Whether `origin` is a package pinned to an app-owned `local/` name.
static bool pinned_local(const struct resolve_origin *origin) {
    return origin->kind == RESOLVE_ORIGIN_PINNED && slice_starts(origin->pinned, TEXT("local/"));
}

// The `memberOf` and `declared` pair of a module declaration, as its package's substitute gives it.
static struct slice_slice_pair_option module_member(const struct module_decl *m) {
    struct json substitute = {};
    struct slice parse_error;
    if (!json_parse(m->substitute, &substitute, &parse_error))
        substitute = json_null();
    struct json member_of = json_member(&substitute, TEXT("memberOf"));
    struct slice text;
    if (!json_is_text(&member_of, &text))
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {text, m->declared}};
}

// The first module of a loaded unit that declares the same member from another package.
static const struct module_decl *member_declared_elsewhere(const struct sources_unit_list *units,
                                                           const struct module_decl *m,
                                                           struct slice_slice_pair ours) {
    EACH (unit, *units)
        EACH (o, unit->file.modules) {
            struct slice_slice_pair_option member = module_member(o);
            if (!slice_equal(o->package, m->package) && member.some
                && slice_equal(member.value.first, ours.first)
                && slice_equal(member.value.second, ours.second))
                return o;
        }
    return nullptr;
}

// load.rs:36-59
struct ast_file_compile_error_list_result_sources_sources_pair load_partial_with_sources(
    struct compile_cx *cx, struct slice path, struct slice src, struct slice app_root,
    struct refused_refused *refused) {
    // Keep the source revisions behind diagnostics even if loading refused a file.
    struct slice root_key = {};
    struct file_error io = {};
    if (!path_canonical(path, &root_key, &io)) {
        struct slice parent = app_root;
        struct slice entry_parent_path = {};
        struct compile_error_list ignored = {};
        if (driver_entry_parent(path, &entry_parent_path, &ignored))
            parent = entry_parent_path;
        struct slice_option name = path_file_name(path);
        root_key = name.some ? path_join(parent, name.value) : parent;
    }
    struct loader loader = loader_new(cx, app_root, path, path, src, root_key);
    struct unit_compile_error_list_result authored = {};
    authored.ok = loader_load_source(&loader, root_key, src, 0, &authored.error);
    struct ast_file loaded_file = {};
    struct compile_error_list loaded_error = {};
    bool loaded_ok = loader_finish(&loader, path, authored, &loaded_file, &loaded_error);
    struct ast_file_compile_error_list_result loaded = {.ok = loaded_ok};
    if (loaded_ok)
        loaded.value = loaded_file;
    else
        loaded.error = loaded_error;
    loader_observe_paths(&loader);
    *refused = TAKE(&loader.refused);
    return (struct ast_file_compile_error_list_result_sources_sources_pair){loaded, loader.sources};
}

// load.rs:73-209
bool loader_load_resolved(struct loader *self, struct resolve_resolved resolved, struct package_step step,
                          struct slice described, struct syntax_span span, size_t *out,
                          struct compile_error_list *error) {
    struct slice key = resolved.key;
    if (path_list_has(self->active, key)) {
        struct compile_error failure = helpers_name_error(
            TEXT("contract-use-cycle"), format("{} returns to a file already being loaded", described), span);
        *error = compile_error_list_from_compile_error(failure);
        return false;
    }
    size_t *cached = slice_size_map_get(self->cache, key);
    if (cached) {
        size_t used = *cached;
        const struct resolve_origin *kept = &self->sources.origins.at[used];
        if (!resolve_origin_equal(kept, &resolved.origin)
            && (pinned_local(kept) || pinned_local(&resolved.origin))) {
            struct compile_error failure = helpers_name_error(
                TEXT("contract-use-local"),
                format("{}: import app-owned modules by their `local/<slug>` name", described), span);
            *error = compile_error_list_from_compile_error(failure);
            return false;
        }
        *out = used;
        return true;
    }
    struct slice_option file_name = path_file_name(key);
    bool is_declaration = (file_name.some && slice_equal(file_name.value, TEXT("exact.json")))
                          || resolved.origin.kind == RESOLVE_ORIGIN_PINNED;
    struct slice used_src = {};
    struct file_error read_error = {};
    bool read = false;
    if (resolved.builtin.some) {
        used_src = resolved.builtin.value;
        read = true;
    } else if (is_declaration) {
        read = declaration_files_read(&self->declaration_files, &resolved, self->app_root, &used_src,
                                      &read_error);
    } else {
        struct slice_option held = compile_cx_held_contract_text(self->cx, key);
        if (held.some) {
            used_src = held.value;
            read = true;
        } else {
            struct active_policy *policy = self->cx->policy.some ? &self->cx->policy.value : nullptr;
            read = resolve_resolved_read_in(&resolved, policy, self->app_root, &used_src, &read_error);
        }
    }
    if (!read) {
        struct slice_option public_name = home(key, &resolved.origin, self->app_root);
        if (public_name.some && !map_public_path(public_name.value))
            public_name = (struct slice_option){};
        struct slice source = public_name.some ? public_name.value : TEXT("the resolved source");
        struct compile_error failure = helpers_name_error(
            TEXT("contract-use-unreadable"), format("{}: {}: {}", described, source, read_error.text), span);
        *error = compile_error_list_from_compile_error(helpers_unreadable_target(failure, public_name));
        return false;
    }
    size_t used = self->sources.paths.count;
    if (self->declaration_files.boundary.some)
        size_size_package_step_pair_map_put(&self->package_paths, used,
                                            (struct size_package_step_pair){span.source_id, step});
    PUSH(&self->sources.paths, key);
    PUSH(&self->sources.origins, resolved.origin);
    PUSH(&self->sources.digests, load_digest(used_src));
    PUSH(&self->sources.texts, used_src);
    PUSH(&self->active, key);
    if (is_declaration) {
        // A package's module declaration (LLP 1133.001), whose
        // `use`s name its implementations' files.
        struct declaration_declaration declaration = {};
        struct declaration_refusal refusal = {};
        if (!declaration_read(key, used_src, (uint32_t)used, &resolved.origin, &self->sources.consulted,
                              &self->declaration_files, &declaration, &refusal)) {
            if (refusal.kind == DECLARATION_REFUSAL_AT_USE) {
                struct slice message =
                    load_public_declaration(refusal.at_use, key, &resolved.origin, self->app_root);
                struct compile_error failure = helpers_name_error(TEXT("contract-use-declaration"),
                                                                  format("{}: {}", described, message), span);
                *error = compile_error_list_from_compile_error(failure);
                return false;
            }
            if (self->keep_going && self->declaration_files.boundary.some) {
                EXTEND(&self->declaration_diagnostics, refusal.at_declaration);
                *error = (struct compile_error_list){};
                return false;
            }
            struct compile_error_list errors = {};
            EACH (diagnostic, refusal.at_declaration)
                PUSH(&errors, preflight_diagnostic_compile_error(*diagnostic));
            *error = errors;
            return false;
        }
        // One package declares a member of a name (LLP 1133.014 D10 item 1).
        EACH (m, declaration.file.modules) {
            struct slice_slice_pair_option ours = module_member(m);
            if (!ours.some)
                continue;
            const struct module_decl *other = member_declared_elsewhere(&self->units, m, ours.value);
            if (other) {
                struct compile_error failure = helpers_name_error(
                    TEXT("module-member-twice"),
                    format("{}: `{}` on `{}` is declared by both {} and {}; an app binds one", described,
                           ours.value.second, ours.value.first, other->package, m->package),
                    span);
                *error = compile_error_list_from_compile_error(failure);
                return false;
            }
        }
        size_package_requirements_option_map_put(&self->package_metadata, used, declaration.requirements);
        if (declaration.implementations.count)
            size_endorsed_list_map_put(&self->sources.endorsed, used, declaration.implementations);
        PUSH(&self->units, ((struct sources_unit){.file = declaration.file, .summary = nullptr}));
        TRY(loader_link(self, key, used, error));
    } else {
        TRY(loader_load_source(self, key, used_src, (uint32_t)used, error));
    }
    (void)POP(&self->active);
    slice_size_map_put(&self->cache, key, used);
    *out = used;
    return true;
}

// load.rs:211-219
struct package_step_list loader_package_path(const struct loader *self, size_t unit) {
    struct package_step_list path = {};
    struct size_package_step_pair *found;
    while ((found = size_size_package_step_pair_map_get(self->package_paths, unit))) {
        PUSH(&path, found->second);
        unit = found->first;
    }
    REVERSE(&path);
    return path;
}

// load.rs:223-228
struct ast_component_list load_take_components(struct ast_file_list *files) {
    // Lowering selects the first component in this merged list.
    struct ast_component_list components = {};
    EACH (file, *files) {
        struct ast_component_list taken = TAKE(&file->components);
        EXTEND(&components, taken);
    }
    return components;
}

// load.rs:230-232
struct slice load_digest(struct slice text) {
    return map_plan_digest(bytes_of_text(text));
}

// load.rs:236-252
// A declaration's refusal, naming its files by public paths: a linked package's directory is
// where this machine keeps it, and the refusal is reported against the importing file.
static struct slice load_public_declaration(struct slice message, struct slice key,
                                            const struct resolve_origin *origin, struct slice app_root) {
    struct slice dir = key;
    struct slice public_name;
    if (origin->kind == RESOLVE_ORIGIN_PACKAGE) {
        dir = origin->package.root;
        public_name = origin->package.name;
    } else {
        struct slice_option home_name = home(key, origin, app_root);
        if (home_name.some && map_public_path(home_name.value))
            public_name = home_name.value;
        else
            public_name = TEXT("the module declaration");
    }
    return slice_replace(message, dir, public_name);
}
