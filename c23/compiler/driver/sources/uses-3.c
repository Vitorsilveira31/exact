// contract/cli/src/sources/uses.rs
#include "../driver.h"

static bool loader_scope_of(struct loader *self, size_t index,
                            struct scope_kind_slice_pair_slice_map_list unique,
                            struct syntax_scope_scope_option_list *scopes,
                            struct slice_scope_kind_slice_pair_list_map_option_list *by_local,
                            struct compile_error *error);
static struct compile_error_option uses_unadmitted_refusal(struct slice text, const struct use_name *name);
static struct slice_scope_kind_slice_pair_list_map uses_local_names(
    struct scope_kind_slice_pair_slice_map names);

// The program-unique name of each shape, by the package that declares it and the shape's name.
MAP(owner_shape_names, struct slice_slice_pair, struct slice, slice_slice_pair_order);

// What one name of a `use` needs from its loader.
struct import_context {
    struct loader *self;
    size_t index, target;
    struct scope_kind_slice_pair_slice_map_list unique;
    struct use_decl *u;
    struct use_name *n;
    struct syntax_scope_scope *from;
    const struct slice_scope_kind_slice_pair_list_map *index_of_from;
    struct scope_kind_slice_pair_slice_map *names;
    struct sources_import_list *imported;
};

struct unadmitted_section {
    struct slice kind, id;
};

static const struct unadmitted_section UNADMITTED_SECTIONS[] = {
    {TEXT("streams"), TEXT("contract-module-stream-unsupported")},
    {TEXT("views"), TEXT("contract-module-view-unsupported")},
    {TEXT("publishedValues"), TEXT("contract-module-published-value-unsupported")},
};

static struct compile_error_list uses_declaration_error(struct slice why, size_t index) {
    struct compile_error error =
        helpers_name_error(TEXT("contract-use-declaration"), why, syntax_span_at(1, 0, 0, (uint32_t)index));
    return LIST_OF(struct compile_error_list, error);
}

// The first unit, in order, that declares `name` in some namespace, as a refusal shows it.
static struct slice uses_file_declaring(const struct loader *self,
                                        struct scope_kind_slice_pair_slice_map_list unique,
                                        struct slice name) {
    for (size_t i = 0; i < unique.count; i++) {
        EACH (entry, unique.at[i]) {
            if (slice_equal(entry->value, name))
                return loader_shown(self, i);
        }
    }
    return (struct slice){};
}

static bool uses_unit_declares_shape(const struct loader *self, size_t unit, struct slice name) {
    EACH (shape, self->units.at[unit].file.shapes) {
        if (slice_equal(shape->name, name))
            return true;
    }
    return false;
}

// Brings the declarations of one name of a `use` into `names`; a refusal is written to `error`.
static bool uses_import_name(struct import_context *c, struct compile_error *error) {
    struct loader *self = c->self;
    const struct use_name *n = c->n;
    struct scope_kind_slice_pair_list found = {};
    struct scope_kind_slice_pair_list *known =
        slice_scope_kind_slice_pair_list_map_get(*c->index_of_from, n->name);
    if (known)
        found = *known;
    if (!found.count) {
        struct compile_error_option refusal = uses_unadmitted_refusal(self->sources.texts.at[c->target], n);
        if (refusal.some) {
            *error = refusal.value;
            return false;
        }
        struct collection_decl_list collections = ast_file_collections(&self->units.at[c->target].file);
        EACH (decl, collections) {
            if (slice_equal(decl->name, n->name)) {
                *error = helpers_name_error(
                    TEXT("contract-use-collection"),
                    format("`{}` is a collection; declare the collection in the file that uses it", n->name),
                    n->span);
                return false;
            }
        }
        *error = helpers_unknown(c->u, n, c->from);
        return false;
    }
    const struct module_decl *m = loader_data_only(self, c->unique, found);
    if (m) {
        struct compile_error refusal;
        if (slice_contains(m->substitute, TEXT("\"bytes\":true")))
            refusal = helpers_name_error(
                TEXT("contract-module-bytes"),
                format("`{}` of `{}` carries bytes, which Contract has none of: call it in "
                       "`app.ts` and send Contract what it needs",
                       m->declared, m->package),
                n->span);
        else
            refusal = helpers_name_error(
                TEXT("module-name-data-only"),
                format("`{}` of `{}` is called from data code alone: its answer would become "
                       "a mutation's value in `state`; call it in `app.ts`, and send what "
                       "the server answers",
                       m->declared, m->package),
                n->span);
        if (!self->keep_going) {
            *error = refusal;
            return false;
        }
        PUSH(&self->edge_errors, refusal);
    }
    EACH (entry, found) {
        enum scope_kind kind = entry->first;
        struct slice to = entry->second;
        struct package_view *view = slice_package_view_map_get(self->sources.views, to);
        if (kind != SCOPE_KIND_COMPONENT)
            view = nullptr;
        bool camera = !n->alias.some && view && slice_equal(view->package, MAPS_PROVIDER);
        struct slice local = camera ? TEXT("map") : use_name_local(n);
        if (view && !camera && !native_is_module_tag(local)) {
            *error = helpers_name_error(
                TEXT("contract-use-view-tag"),
                format("Give `{}` a lowercase, hyphenated view tag with `as`.", n->name), n->span);
            return false;
        }
        if (view) {
            EACH (from_entry, c->from->names) {
                struct slice owner, member;
                if (!slice_split_once(from_entry->key.second, TEXT("."), &owner, &member))
                    continue;
                if (from_entry->key.first == SCOPE_KIND_CALL && slice_equal(owner, n->name)) {
                    struct scope_kind_slice_pair key = {SCOPE_KIND_CALL,
                                                        format("{}.{}", use_name_local(n), member)};
                    scope_kind_slice_pair_slice_map_put(c->names, key, from_entry->value);
                }
            }
        }
        struct scope_kind_slice_pair key = {kind, local};
        struct slice *prior = scope_kind_slice_pair_slice_map_get(*c->names, key);
        if (!prior) {
            scope_kind_slice_pair_slice_map_put(c->names, key, to);
        } else if (!slice_equal(*prior, to)) {
            if (scope_kind_slice_pair_slice_map_has(c->unique.at[c->index], key)) {
                *error = helpers_name_error(
                    TEXT("contract-use-shadows"),
                    format("`use {}` brings a {} `{}` that this file declares too; rename one "
                           "with `as`",
                           n->name, scope_kind_what(kind), use_name_local(n)),
                    n->span);
                return false;
            }
            // Named by the files that declare them: two files' declarations are two however alike their text
            // (LLP 1091 D7).
            struct slice to_file = uses_file_declaring(self, c->unique, to);
            struct slice prior_file = uses_file_declaring(self, c->unique, *prior);
            *error = helpers_name_error(
                TEXT("contract-use-duplicate"),
                format("`use {}` brings the {} `{}` declared in {}, and another `use` already "
                       "brought the one declared in {}: a declaration is its file's, however "
                       "alike the two read; declare it once and `use` it from that file, or "
                       "rename one with `as`",
                       n->name, scope_kind_what(kind), use_name_local(n), to_file, prior_file),
                n->span);
            return false;
        }
        struct sources_import item = {n->span, kind, to};
        PUSH(c->imported, item);
    }
    return true;
}

// uses.rs:687-772
bool loader_import_scopes(struct loader *self,
                          struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *out,
                          struct compile_error_list *error) {
    struct scope_kind_slice_pair_slice_map_list unique = loader_unique_names(self);
    struct owner_shape_names shapes = {};
    for (size_t index = 0; index < unique.count; index++) {
        struct scope_kind_slice_pair_slice_map *names = &unique.at[index];
        struct resolve_origin *origin = &self->sources.origins.at[index];
        if (origin->kind != RESOLVE_ORIGIN_PINNED)
            continue;
        struct slice id = origin->pinned;
        struct slice provider;
        if (slice_equal(id, SHADER_PACKAGE_ID)) {
            struct scope_kind_slice_pair surface = {SCOPE_KIND_CALL, SURFACE};
            scope_kind_slice_pair_slice_map_put(names, surface, SHADER);
            continue;
        }
        if (slice_equal(id, MAPS_PACKAGE_ID)) {
            provider = MAPS_PROVIDER;
        } else if (slice_starts(id, TEXT("local/"))) {
            provider = id;
        } else {
            const struct standard_view *view = local_standard_view(id);
            if (!view)
                continue;
            provider = view->provider;
        }
        struct json declaration;
        struct slice parse_error;
        if (!json_parse(self->sources.texts.at[index], &declaration, &parse_error)) {
            *error = uses_declaration_error(parse_error, index);
            return false;
        }
        // One declaration per originating package and shape, even when
        // two providers share a record through a type-only import.
        EACH (shape, self->units.at[index].file.shapes) {
            struct json origins = json_member(&declaration, TEXT("shapeOrigins"));
            struct json origin_json = json_member(&origins, shape->name);
            struct slice owner = id, origin_text;
            if (json_is_text(&origin_json, &origin_text))
                owner = origin_text;
            struct scope_kind_slice_pair key = {SCOPE_KIND_CALL, shape->name};
            struct slice_slice_pair shape_key = {owner, shape->name};
            bool fresh;
            struct slice *name = owner_shape_names_entry(&shapes, shape_key, &fresh);
            if (fresh) {
                struct slice *declared = scope_kind_slice_pair_slice_map_get(*names, key);
                if (!declared)
                    UNREACHABLE("every shape of a unit has a program-unique name");
                *name = *declared;
            }
            scope_kind_slice_pair_slice_map_put(names, key, *name);
        }
        struct slice_package_view_pair_list views = {};
        struct slice views_error;
        if (!package_views_local(provider, &declaration, *names, &views, &views_error)) {
            *error = uses_declaration_error(views_error, index);
            return false;
        }
        EACH (pair, views) {
            struct slice declared = pair->first;
            struct package_view view = pair->second;
            // A view-only package has no operation row to carry its pinned schema.
            if (!preflight_admits_source(id, TEXT("views"), declared))
                continue;
            struct slice digest = self->sources.digests.at[index];
            if (slice_equal(provider, MAPS_PROVIDER)) {
                view.extension = format("{}{}", CAMERA, digest);
            } else {
                const struct standard_view *standard = local_standard_view(provider);
                if (standard)
                    view.extension = standard_view_request(standard, digest);
            }
            EACH (entry, *names) {
                struct slice owner;
                if (entry->key.first == SCOPE_KIND_CALL
                    && slice_split_once(entry->key.second, TEXT("."), &owner, nullptr)
                    && slice_equal(owner, declared))
                    entry->value = format("@{}/{}", id, entry->key.second);
            }
            struct scope_kind_slice_pair component = {SCOPE_KIND_COMPONENT, declared};
            scope_kind_slice_pair_slice_map_put(names, component, view.tag);
            slice_slice_slice_list_map_shared_map_put(&self->units.at[index].file.view_events, view.tag,
                                                      view.declared.events);
            slice_package_view_map_put(&self->sources.views, view.tag, view);
        }
    }
    struct syntax_scope_scope_option_list scopes = {};
    struct slice_scope_kind_slice_pair_list_map_option_list by_local = {};
    for (size_t index = 0; index < self->units.count; index++) {
        PUSH(&scopes, (struct syntax_scope_scope_option){});
        PUSH(&by_local, (struct slice_scope_kind_slice_pair_list_map_option){});
    }
    self->sources.imports.count = 0;
    for (size_t index = 0; index < self->units.count; index++) {
        struct compile_error scope_error;
        if (!loader_scope_of(self, index, unique, &scopes, &by_local, &scope_error)) {
            *error = LIST_OF(struct compile_error_list, scope_error);
            return false;
        }
    }
    *out = (struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair){};
    out->first = unique;
    for (uint32_t index = 0; index < scopes.count; index++) {
        if (!scopes.at[index].some)
            UNREACHABLE("every unit is scoped");
        PUSH(&out->second, scopes.at[index].value);
    }
    return true;
}

// A unit's scope: its own declarations and the names its uses bring. A used file's scope is what
// can be named from it, its uses included, so a file can gather a library's names for others (LLP
// 1091 D3).
// uses.rs:779-967
static bool loader_scope_of(struct loader *self, size_t index,
                            struct scope_kind_slice_pair_slice_map_list unique,
                            struct syntax_scope_scope_option_list *scopes,
                            struct slice_scope_kind_slice_pair_list_map_option_list *by_local,
                            struct compile_error *error) {
    if (scopes->at[index].some)
        return true;
    struct size_list targets = self->units.at[index].targets;
    struct use_decl_list uses = self->units.at[index].file.uses;
    uint32_t count = uses.count < targets.count ? uses.count : targets.count;
    for (uint32_t i = 0; i < count; i++) {
        size_t target = targets.at[i];
        if (!loader_declaration_shapes(self, index, target, &uses.at[i]))
            if (!loader_scope_of(self, target, unique, scopes, by_local, error))
                return false;
    }
    struct scope_kind_slice_pair_slice_map names = scope_kind_slice_pair_slice_map_clone(unique.at[index]);
    for (uint32_t i = 0; i < count; i++) {
        size_t target = targets.at[i];
        struct use_decl *u = &uses.at[i];
        // These imports read direct shape declarations, so reciprocal
        // interface/implementation imports need no recursive scope walk.
        struct syntax_scope_scope direct = syntax_scope_scope_default();
        struct slice_scope_kind_slice_pair_list_map direct_local = {};
        struct syntax_scope_scope *from;
        const struct slice_scope_kind_slice_pair_list_map *index_of_from;
        if (loader_declaration_shapes(self, index, target, u)) {
            direct.names = unique.at[target];
            direct_local = uses_local_names(direct.names);
            from = &direct;
            index_of_from = &direct_local;
        } else {
            if (!scopes->at[target].some)
                UNREACHABLE("a used file is scoped before its user");
            if (!by_local->at[target].some)
                UNREACHABLE("a used file is indexed with its scope");
            from = &scopes->at[target].value;
            index_of_from = &by_local->at[target].value;
        }
        EACH (n, u->names) {
            struct sources_import_list imported = {};
            struct import_context context = {self, index, target,        unique, u,
                                             n,    from,  index_of_from, &names, &imported};
            struct compile_error refusal;
            bool ok = uses_import_name(&context, &refusal);
            EXTEND(&self->sources.imports, imported);
            if (!ok) {
                if (!self->keep_going) {
                    *error = refusal;
                    return false;
                }
                PUSH(&self->edge_errors, refusal);
            }
        }
    }
    by_local->at[index] = (struct slice_scope_kind_slice_pair_list_map_option){true, uses_local_names(names)};
    struct syntax_scope_scope scope = syntax_scope_scope_default();
    scope.names = names;
    scope.roster = helpers_compiler_call;
    scopes->at[index] = (struct syntax_scope_scope_option){true, scope};
    return true;
}

// uses.rs:971-985
bool loader_declaration_shapes(const struct loader *self, size_t from, size_t to, const struct use_decl *u) {
    size_t files[2] = {from, to};
    for (size_t i = 0; i < 2; i++) {
        struct slice_option file = path_file_name(self->sources.paths.at[files[i]]);
        if (!file.some || !slice_is(file.value, "exact.json"))
            return false;
    }
    EACH (name, u->names) {
        if (!uses_unit_declares_shape(self, to, name->name))
            return false;
    }
    return true;
}

// uses.rs:988-1012
static struct compile_error_option uses_unadmitted_refusal(struct slice text, const struct use_name *name) {
    struct json declaration;
    struct slice parse_error;
    if (!json_parse(text, &declaration, &parse_error))
        return (struct compile_error_option){};
    struct json kind = json_member(&declaration, TEXT("kind"));
    struct slice kind_text;
    if (!json_is_text(&kind, &kind_text) || !slice_is(kind_text, "module-schema"))
        return (struct compile_error_option){};
    for (size_t i = 0; i < sizeof UNADMITTED_SECTIONS / sizeof *UNADMITTED_SECTIONS; i++) {
        const struct unadmitted_section *section = &UNADMITTED_SECTIONS[i];
        struct json listed = json_member(&declaration, section->kind);
        if (!json_get(&listed, name->name))
            continue;
        struct json package_json = json_member(&declaration, TEXT("name"));
        struct slice package;
        if (!json_is_text(&package_json, &package))
            return (struct compile_error_option){};
        struct compile_error refusal =
            helpers_name_error(section->id,
                               format("`{}` declares `{}` under `{}`, which is not admitted from Contract in "
                                      "this slice. Remove this "
                                      "import.",
                                      package, name->name, section->kind),
                               name->span);
        return (struct compile_error_option){true, refusal};
    }
    return (struct compile_error_option){};
}

// Preserve namespace order when one spelling has several meanings.
// uses.rs:1015-1027
static struct slice_scope_kind_slice_pair_list_map uses_local_names(
    struct scope_kind_slice_pair_slice_map names) {
    struct slice_scope_kind_slice_pair_list_map local = {};
    EACH (entry, names) {
        bool fresh;
        struct scope_kind_slice_pair_list *meanings =
            slice_scope_kind_slice_pair_list_map_entry(&local, entry->key.second, &fresh);
        struct scope_kind_slice_pair meaning = {entry->key.first, entry->value};
        PUSH(meanings, meaning);
    }
    EACH (entry, local) {
        SORT(&entry->value, scope_kind_slice_pair_order);
    }
    return local;
}
