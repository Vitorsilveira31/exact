// contract/cli/src/sources/static_data.rs
#include "../driver.h"

enum : size_t { MAX_STATIC_DATA_BYTES = 16777216 };

LIST(static_data_loaded_list, struct loaded_data_file_option);

static bool loader_resolve_and_read_data(struct loader *self, struct slice name, struct slice spec,
                                         struct syntax_span span, struct slice dir,
                                         const struct resolve_origin *from,
                                         struct slice_loaded_data_file_map *cache,
                                         struct loaded_data_file *out, struct compile_error *error);

static bool data_fail(struct compile_error *error, struct compile_error e) {
    *error = e;
    return false;
}

// The format that an extension selects, when it is one of the admitted extensions.
static bool static_data_format_of(struct slice_option extension, enum static_data_format *out) {
    if (!extension.some)
        return false;
    if (slice_is(extension.value, "json")) {
        *out = STATIC_DATA_FORMAT_JSON;
        return true;
    }
    if (slice_in(extension.value, "md", "txt")) {
        *out = STATIC_DATA_FORMAT_TEXT;
        return true;
    }
    return false;
}

// Whether `spec` is not a relative path that begins with `./` or `../` and uses `/` separators.
static bool static_data_bad_spec(struct slice spec) {
    if (!slice_starts(spec, TEXT("./")) && !slice_starts(spec, TEXT("../")))
        return true;
    if (slice_contains(spec, TEXT("\\")) || slice_contains(spec, TEXT("\0"))
        || slice_contains(spec, TEXT("?")) || slice_contains(spec, TEXT("#")))
        return true;
    struct slice_list parts = slice_split(spec, TEXT("/"));
    for (uint32_t i = 0; i < parts.count; i++) {
        if (!parts.at[i].length || (i > 0 && slice_is(parts.at[i], ".")))
            return true;
    }
    return false;
}

// The error of a file that cannot be read, naming the file by its public path when it has one.
static struct compile_error static_data_unreadable(struct loader *self, struct slice name, struct slice spec,
                                                   struct syntax_span span, struct slice dir,
                                                   const struct resolve_origin *from, struct slice root,
                                                   struct slice io) {
    struct compile_error error = helpers_name_error(
        TEXT("data-unreadable"), format("`data {} from \"{}\"`: {}", name, spec, io), span);
    struct slice_option target = {};
    struct slice canonical_dir = {};
    struct file_error failure = {};
    if (path_canonical(dir, &canonical_dir, &failure)) {
        struct slice path = resolve_lexical(path_join(canonical_dir, spec));
        if (path_starts_with(path, root)) {
            struct slice_slice_slice_pair_option_pair_option named =
                home_named_home(path, from, self->app_root, true);
            if (named.some && map_public_path(named.value.first))
                target = (struct slice_option){true, named.value.first};
        }
    }
    return helpers_unreadable_target(error, target);
}

// static_data.rs:47-101
bool loader_load_static_data(struct loader *self, struct compile_error_list *error) {
    struct compile_error_list errors = {};
    uint32_t unit_count = self->units.count;
    // Record canonical paths we already appended to `sources` so shared files
    // are read and hashed once while every `DataDecl` receives the same `Arc<str>`.
    struct slice_loaded_data_file_map loaded_cache = {};

    for (uint32_t index = 0; index < unit_count; index++) {
        if (!ast_file_data_decls(&self->units.at[index].file).count)
            continue;
        struct slice unit_path = self->sources.paths.at[index];
        struct slice_option parent = path_parent(unit_path);
        struct slice dir = parent.some ? parent.value : self->app_root;
        struct resolve_origin from = resolve_origin_clone(&self->sources.origins.at[index]);

        struct data_decl_list decls =
            data_decl_list_clone(name_spans_vnext_mut(&self->units.at[index].file.names)->data_decls);
        struct static_data_loaded_list results = {};
        EACH (decl, decls) {
            if (decl->inline_expr.some) {
                PUSH(&results, {});
                continue;
            }
            struct loaded_data_file loaded = {};
            struct compile_error failure = {};
            if (loader_resolve_and_read_data(self, decl->name, decl->path, decl->path_span, dir, &from,
                                             &loaded_cache, &loaded, &failure)) {
                PUSH(&results, {true, loaded});
            } else {
                PUSH(&errors, failure);
                PUSH(&results, {});
            }
        }
        struct data_decl_list *dst = &name_spans_vnext_mut(&self->units.at[index].file.names)->data_decls;
        for (uint32_t i = 0; i < dst->count && i < results.count; i++)
            dst->at[i].loaded = results.at[i];
    }

    if (!errors.count)
        return true;
    *error = errors;
    return false;
}

// static_data.rs:103-291
static bool loader_resolve_and_read_data(struct loader *self, struct slice name, struct slice spec,
                                         struct syntax_span span, struct slice dir,
                                         const struct resolve_origin *from,
                                         struct slice_loaded_data_file_map *cache,
                                         struct loaded_data_file *out, struct compile_error *error) {
    struct slice_option root_option = resolve_origin_root(from, self->app_root);
    if (!root_option.some)
        return data_fail(
            error,
            helpers_name_error(
                TEXT("data-path-outside-root"),
                format("`data {} from \"{}\"` is not permitted in a built-in module", name, spec), span));
    struct slice root = root_option.value;

    if (static_data_bad_spec(spec))
        return data_fail(error, helpers_name_error(TEXT("data-path-invalid"),
                                                   format("`data {} from \"{}\"` requires a relative path "
                                                          "beginning with `./` or `../` using `/` separators",
                                                          name, spec),
                                                   span));

    enum static_data_format spec_format = {};
    if (!static_data_format_of(path_extension(spec), &spec_format))
        return data_fail(error,
                         helpers_name_error(TEXT("data-unsupported-format"),
                                            format("`data {} from \"{}\"` has an unsupported file extension; "
                                                   "only `.json`, `.md`, and `.txt` are supported",
                                                   name, spec),
                                            span));

    struct slice target = path_join(dir, spec);
    struct slice folded = resolve_lexical(target);
    if (path_starts_with(folded, root))
        PUSH(&self->sources.consulted, folded);
    struct path_component_list parts = path_components(target);
    struct path_component_list kept = {};
    EACH (part, parts) {
        if (part->kind != PATH_CURRENT)
            PUSH(&kept, *part);
    }
    PUSH(&self->sources.consulted, path_of(kept));

    struct slice key = {};
    struct file_error failure = {};
    if (!path_canonical(target, &key, &failure))
        return data_fail(error,
                         static_data_unreadable(self, name, spec, span, dir, from, root, failure.text));
    if (!path_starts_with(key, root)) {
        struct slice what = from->kind == RESOLVE_ORIGIN_PACKAGE
                                ? format("the package `{}`", from->package.name)
                                : TEXT("the app directory");
        return data_fail(
            error, helpers_name_error(TEXT("data-path-outside-root"),
                                      format("`data {} from \"{}\"` leaves {}", name, spec, what), span));
    }

    struct loaded_data_file *existing = slice_loaded_data_file_map_get(*cache, key);
    if (existing) {
        if (existing->format != spec_format)
            return data_fail(
                error, helpers_name_error(
                           TEXT("data-unsupported-format"),
                           format("`data {} from \"{}\"` resolves to a file with a different format category",
                                  name, spec),
                           span));
        *out = loaded_data_file_clone(existing);
        return true;
    }

    // Verify the resolved canonical target's extension also matches (protects against
    // symlinks inside the root pointing to a file with a different extension).
    enum static_data_format canonical_format = {};
    if (!static_data_format_of(path_extension(key), &canonical_format))
        return data_fail(error,
                         helpers_name_error(TEXT("data-unsupported-format"),
                                            format("`data {} from \"{}\"` resolves to an unsupported file "
                                                   "extension; only `.json`, `.md`, and `.txt` are supported",
                                                   name, spec),
                                            span));
    if (spec_format != canonical_format)
        return data_fail(
            error, helpers_name_error(
                       TEXT("data-unsupported-format"),
                       format("`data {} from \"{}\"` resolves to a file with a different format category",
                              name, spec),
                       span));

    struct active_policy *policy = self->cx->policy.some ? &self->cx->policy.value : nullptr;
    struct u8_list bytes = {};
    struct static_data_read_error read_error = {};
    if (!workspace_policy_read_static_data_bytes(policy, root, key, MAX_STATIC_DATA_BYTES, &bytes,
                                                 &read_error)) {
        switch (read_error.kind) {
        case STATIC_DATA_READ_ERROR_OUTSIDE_POLICY_ROOT:
            return data_fail(
                error,
                helpers_name_error(
                    TEXT("data-path-outside-root"),
                    format("`data {} from \"{}\"` leaves the active workspace policy root", name, spec),
                    span));
        case STATIC_DATA_READ_ERROR_TOO_LARGE: {
            size_t limit = read_error.too_large.limit;
            struct slice message =
                limit < MAX_STATIC_DATA_BYTES
                    ? format("`data {} from \"{}\"` exceeds the active workspace read limit ({} bytes)", name,
                             spec, limit)
                    : format("`data {} from \"{}\"` exceeds the 16 MiB ({} bytes) static data file limit",
                             name, spec, MAX_STATIC_DATA_BYTES);
            return data_fail(error, helpers_name_error(TEXT("data-file-too-large"), message, span));
        }
        case STATIC_DATA_READ_ERROR_IO:
            return data_fail(error,
                             static_data_unreadable(self, name, spec, span, dir, from, root, read_error.io));
        }
        UNREACHABLE("static data read error kind");
    }

    struct slice arc = {};
    struct slice utf8_error = {};
    if (!compile_cx_intern_cached_data_bytes(self->cx, key, bytes, &arc, &utf8_error))
        return data_fail(error, helpers_name_error(TEXT("data-invalid-utf8"),
                                                   format("`data {} from \"{}\"` is not valid UTF-8: {}",
                                                          name, spec, utf8_error),
                                                   span));

    struct slice display_path = spec;
    struct slice_option shown = home(key, from, self->app_root);
    if (shown.some && map_public_path(shown.value))
        display_path = shown.value;

    if (!slice_list_has(self->sources.paths, key)) {
        PUSH(&self->sources.paths, key);
        PUSH(&self->sources.origins, resolve_origin_clone(from));
        PUSH(&self->sources.digests, load_digest(arc));
        PUSH(&self->sources.texts, arc);
        uint32_t count = self->sources.paths.count;
        if (self->sources.homes.count > count)
            self->sources.homes.count = count;
        while (self->sources.homes.count < count)
            PUSH(&self->sources.homes, (struct slice_option){});
        self->sources.homes.at[count - 1] = (struct slice_option){true, display_path};
    }

    struct loaded_data_file loaded = {canonical_format, display_path, arc};
    slice_loaded_data_file_map_put(cache, key, loaded);
    *out = loaded;
    return true;
}
