// contract/cli/src/sources/unique_names.rs
#include "../driver.h"

SET(scope_kind_slice_pair_set, struct scope_kind_slice_pair, scope_kind_slice_pair_order);
MAP(scope_kind_slice_pair_size_list_map, struct scope_kind_slice_pair, struct size_list,
    scope_kind_slice_pair_order);

// What the checks of one name read: the loader, each unit's summary, the files that bind each name, and the
// declarations taken so far.
struct unique_context {
    const struct loader *self;
    struct file_ref_summary_list summaries;
    // Each name to the files that bind it outside a members block, and to those whose block binds it.
    struct slice_size_list_map bound_by;
    struct slice_size_list_map in_blocks_by;
    // Each unit's listing file, when it is a members file.
    struct size_option_list listed;
    struct scope_kind_slice_pair_set taken;
};

// Each name to the files that bind it, by index.
static struct slice_size_list_map unique_files_by_name(struct slice_set_list files) {
    struct slice_size_list_map by = {};
    for (uint32_t file = 0; file < files.count; file++) {
        EACH (name, files.at[file]) {
            struct size_list *list = slice_size_list_map_entry(&by, *name, nullptr);
            PUSH(list, file);
        }
    }
    return by;
}

static bool unit_has_fn(const struct sources_unit *unit, struct slice name) {
    EACH (f, unit->file.fns) {
        if (slice_equal(f->name, name))
            return true;
    }
    return false;
}

static bool unit_has_shape(const struct sources_unit *unit, struct slice name) {
    EACH (s, unit->file.shapes) {
        if (slice_equal(s->name, name))
            return true;
    }
    return false;
}

// Whether a `use` of `unit` brings a call named `name` from the file it names.
static bool unit_uses_callable(const struct loader *self, const struct sources_unit *unit,
                               struct slice name) {
    uint32_t count =
        unit->file.uses.count < unit->targets.count ? unit->file.uses.count : unit->targets.count;
    for (uint32_t i = 0; i < count; i++) {
        const struct use_decl *use = &unit->file.uses.at[i];
        for (uint32_t k = 0; k < use->names.count; k++) {
            const struct use_name *n = &use->names.at[k];
            if (!slice_equal(use_name_local(n), name))
                continue;
            struct scope_kind_slice_pair_list declared =
                helpers_declarations(&self->units.at[unit->targets.at[i]].file);
            EACH (d, declared) {
                if (d->first == SCOPE_KIND_CALL && slice_equal(d->second, n->name))
                    return true;
            }
        }
    }
    return false;
}

// Whether another file calls `name` without declaring or naming it, so that this file's declaration would
// capture that call.
// unique_names.rs:85-104
static bool unique_captured(const struct unique_context *c, size_t index, struct slice name) {
    if (!helpers_compiler_call(name))
        return false;
    for (size_t other = 0; other < c->self->units.count; other++) {
        const struct sources_unit *unit = &c->self->units.at[other];
        if (other == index || !slice_set_has(c->summaries.at[other].called, name))
            continue;
        if (unit_uses_callable(c->self, unit, name) || unit_has_fn(unit, name) || unit_has_shape(unit, name))
            continue;
        return true;
    }
    return false;
}

// Whether a file other than `index` binds `name`.
static bool unique_bound_by_other(struct slice_size_list_map by, struct slice name, size_t index) {
    const struct size_list *files = slice_size_list_map_get(by, name);
    if (!files)
        return false;
    for (uint32_t i = 0; i < files->count; i++) {
        if (files->at[i] != index)
            return true;
    }
    return false;
}

// Whether a members block of a file that is not the listing file of `index` binds `name`.
static bool unique_in_block_elsewhere(const struct unique_context *c, struct slice name, size_t index) {
    const struct size_list *files = slice_size_list_map_get(c->in_blocks_by, name);
    if (!files)
        return false;
    for (uint32_t i = 0; i < files->count; i++) {
        struct size_option listing = c->listed.at[files->at[i]];
        if (!listing.some || listing.value != index)
            return true;
    }
    return false;
}

// Whether a declaration of `kind` in unit `index` may not take `name`.
// unique_names.rs:107-130
static bool unique_roster(const struct unique_context *c, size_t index, enum scope_kind kind,
                          struct slice name) {
    if (kind != SCOPE_KIND_CALL)
        return false;
    const struct sources_unit *unit = &c->self->units.at[index];
    if (slice_is(name, "action") || slice_list_has(STATUS_CALLS, name))
        return true;
    if (slice_is(name, "dial") && unit_has_fn(unit, name))
        return true;
    if (slice_is(name, "path") && unit_has_shape(unit, name))
        return true;
    if (index > 0 && stdlib_from_name(name).some)
        return true;
    if (unique_captured(c, index, name))
        return true;
    return unique_bound_by_other(c->bound_by, name, index) || unique_in_block_elsewhere(c, name, index);
}

// A generated name is no binding's in any file either.
// unique_names.rs:131-136
static bool unique_bound_anywhere(const struct unique_context *c, struct slice name, struct slice unique) {
    return !slice_equal(unique, name)
           && (slice_size_list_map_has(c->bound_by, unique)
               || slice_size_list_map_has(c->in_blocks_by, unique));
}

// The file's stem, with each character that is not an ASCII letter or digit replaced by `_`.
// unique_names.rs:64-70
static struct slice unique_stem(struct slice path) {
    struct slice_option stem = path_file_stem(path);
    struct slice text = stem.some ? stem.value : TEXT("file");
    struct builder b = {};
    for (uint32_t i = 0; i < text.length;) {
        uint32_t code = next_code_point(text, &i);
        if (is_ascii_alphanumeric(code))
            put_code_point(&b, code);
        else
            put_byte(&b, '_');
    }
    return built(&b);
}

// unique_names.rs:11-154
struct scope_kind_slice_pair_slice_map_list loader_unique_names(const struct loader *self) {
    bool use_cached = !self->vars.some && !self->motion.count;
    struct file_ref_summary_list summaries = {};
    for (size_t index = 0; index < self->units.count; index++) {
        const struct sources_unit *unit = &self->units.at[index];
        if (use_cached && unit->summary)
            PUSH(&summaries, file_ref_summary_clone(unit->summary));
        else
            PUSH(&summaries, summary(&unit->file));
    }

    struct unique_context c = {.self = self, .summaries = summaries};
    struct slice_set data = loader_data_sources_from(self, summaries);
    EACH (name, data)
        scope_kind_slice_pair_set_add(&c.taken, (struct scope_kind_slice_pair){SCOPE_KIND_CALL, *name});
    // A visible declaration shadows Array during rescoping. Keep hidden declarations from taking the
    // receiver's name after files merge.
    for (size_t index = 0; index < summaries.count; index++) {
        if (slice_set_has(summaries.at[index].called, ARRAY_FROM_LENGTH)) {
            scope_kind_slice_pair_set_add(&c.taken,
                                          (struct scope_kind_slice_pair){SCOPE_KIND_CALL, TEXT("Array")});
            break;
        }
    }

    c.listed = loader_listed_by(self);
    struct slice_set_list_slice_set_list_pair scopes = loader_bindings_by_file_from(self, summaries);
    c.bound_by = unique_files_by_name(scopes.first);
    c.in_blocks_by = unique_files_by_name(scopes.second);

    struct scope_kind_slice_pair_slice_map_list result = {};
    for (size_t index = 0; index < self->units.count; index++) {
        const struct sources_unit *unit = &self->units.at[index];
        struct slice stem = unique_stem(self->sources.paths.at[index]);
        struct scope_kind_slice_pair_slice_map own = {};
        struct scope_kind_slice_pair_list decls = helpers_declarations(&unit->file);
        EACH (decl, decls) {
            struct scope_kind_slice_pair key = *decl;
            if (scope_kind_slice_pair_slice_map_has(own, key))
                continue;
            struct slice unique = decl->second;
            uint32_t n = 1;
            while (scope_kind_slice_pair_set_has(c.taken, (struct scope_kind_slice_pair){decl->first, unique})
                   || unique_roster(&c, index, decl->first, unique)
                   || unique_bound_anywhere(&c, decl->second, unique)) {
                n++;
                unique = n == 2 ? format("{}__{}", decl->second, stem)
                                : format("{}__{}_{}", decl->second, stem, n - 1);
            }
            scope_kind_slice_pair_set_add(&c.taken, (struct scope_kind_slice_pair){decl->first, unique});
            scope_kind_slice_pair_slice_map_put(&own, key, unique);
        }
        PUSH(&result, own);
    }
    return result;
}

// The declaration of `declared` in namespace `kind`, which the file `index` does not see: the names of the
// files that declare the same name.
static struct elsewhere unique_elsewhere(size_t index, struct slice file, enum scope_kind kind,
                                         struct slice declared,
                                         const struct scope_kind_slice_pair_size_list_map *declaring) {
    const struct size_list *found =
        scope_kind_slice_pair_size_list_map_get(*declaring, (struct scope_kind_slice_pair){kind, declared});
    return (struct elsewhere){file, index, declared, found ? size_list_clone(*found) : (struct size_list){}};
}

// unique_names.rs:159-191
struct scope_kind_slice_pair_elsewhere_map loader_declared_elsewhere(
    const struct loader *self, struct scope_kind_slice_pair_slice_map_list unique) {
    struct scope_kind_slice_pair_size_list_map declaring = {};
    for (size_t index = 0; index < unique.count; index++) {
        EACH (entry, unique.at[index]) {
            struct size_list *list =
                scope_kind_slice_pair_size_list_map_entry(&declaring, entry->key, nullptr);
            PUSH(list, index);
        }
    }

    struct scope_kind_slice_pair_elsewhere_map out = {};
    for (size_t index = 0; index < self->units.count; index++) {
        const struct sources_unit *unit = &self->units.at[index];
        struct slice file = loader_shown(self, index);
        struct scope_kind_slice_pair_list decls = helpers_declarations(&unit->file);
        EACH (decl, decls) {
            bool fresh;
            struct elsewhere *place = scope_kind_slice_pair_elsewhere_map_entry(&out, *decl, &fresh);
            if (fresh)
                *place = unique_elsewhere(index, file, decl->first, decl->second, &declaring);
        }
        EACH (entry, unique.at[index]) {
            struct scope_kind_slice_pair generated = {entry->key.first, entry->value};
            bool fresh;
            struct elsewhere *place = scope_kind_slice_pair_elsewhere_map_entry(&out, generated, &fresh);
            if (fresh)
                *place = unique_elsewhere(index, file, entry->key.first, entry->key.second, &declaring);
        }
    }
    return out;
}
