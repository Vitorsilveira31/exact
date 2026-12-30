// contract/cli/src/sources.rs
#include "driver.h"

// A unit and the references in it that another file declares.
struct loader_missing_unit {
    size_t unit;
    struct scope_missing_elsewhere_pair_list found;
};
LIST(loader_missing_list, struct loader_missing_unit);

// A refusal that ends the pass with one syntax error.
static bool loader_refuse_one(struct syntax_error e, struct compile_error_list *error) {
    *error = LIST_OF(struct compile_error_list, compile_error_from_syntax_error(e));
    return false;
}

// The program-unique name of the call `name` in a file's scope, or null when the file declares none.
static const struct slice *loader_unique_call(struct scope_kind_slice_pair_slice_map unique,
                                              struct slice name) {
    return scope_kind_slice_pair_slice_map_get(unique, (struct scope_kind_slice_pair){SCOPE_KIND_CALL, name});
}

static void loader_add_unique_call(struct slice_set *set, struct scope_kind_slice_pair_slice_map unique,
                                   struct slice name) {
    const struct slice *found = loader_unique_call(unique, name);
    if (found)
        slice_set_add(set, *found);
}

// Whether `node` is an element of the tag `child`, or of the map's tag with an attribute `prop`.
static bool loader_node_reads_layer(const struct ast_node *node, struct slice child, struct slice prop,
                                    const struct package_view *map) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    if (slice_equal(node->element.tag, child))
        return true;
    if (!map || !slice_equal(map->tag, node->element.tag))
        return false;
    EACH (attr, node->element.attrs)
        if (slice_equal(attr->name, prop))
            return true;
    return false;
}

// Whether a unit that is not pinned names one of `types`, or has an element that reads the layer.
static bool loader_layer_used(const struct loader *self, const struct package_view *map, struct slice child,
                              struct slice prop, struct slice_list types) {
    size_t count = self->units.count;
    if (self->sources.origins.count < count)
        count = self->sources.origins.count;
    if (self->sources.texts.count < count)
        count = self->sources.texts.count;
    for (size_t i = 0; i < count; i++) {
        if (self->sources.origins.at[i].kind == RESOLVE_ORIGIN_PINNED)
            continue;
        struct slice text = self->sources.texts.at[i];
        EACH (name, types)
            if (slice_contains(text, *name))
                return true;
        EACH (component, self->units.at[i].file.components)
            EACH (node, ast_node_walk(component->view))
                if (loader_node_reads_layer(*node, child, prop, map))
                    return true;
    }
    return false;
}

// Whether a shape of the map layer is kept: the map's points, filter and user shapes only when used.
static bool loader_maps_shape_kept(struct slice name, bool points, bool user) {
    if (slice_in(name, "MapPoints", "MapFilter"))
        return points;
    if (slice_is(name, "MapUser"))
        return user;
    return true;
}

// Whether a use that brings `pair`'s declaration into unit `index` can be proposed.
static bool loader_proposable(const struct loader *self, size_t index,
                              const struct scope_missing_elsewhere_pair *pair) {
    const struct elsewhere *e = &pair->second;
    if (!slice_equal(e->declared, pair->first.name))
        return false;
    size_t others = 0;
    EACH (declarer, e->declaring)
        others += *declarer != index;
    return others == 1 && !loader_clash(self, index, e->unit, pair->first.name).some
           && loader_specifier(self, index, e->unit).some;
}

// Font faces in the order of Rust's tuples `(weight, italic, source)`.
static int loader_merge_face_order(const void *a, const void *b) {
    const struct font_face_decl *x = a, *y = b;
    if (x->weight.some != y->weight.some)
        return x->weight.some ? 1 : -1;
    if (x->weight.some)
        for (uint32_t i = 0; i < 2; i++)
            if (x->weight.value.at[i] != y->weight.value.at[i])
                return x->weight.value.at[i] < y->weight.value.at[i] ? -1 : 1;
    if (x->italic != y->italic)
        return x->italic ? 1 : -1;
    return slice_order(&x->source, &y->source);
}

static bool loader_merge_face_equal(const struct font_face_decl *a, const struct font_face_decl *b) {
    if (a->weight.some != b->weight.some)
        return false;
    for (uint32_t i = 0; a->weight.some && i < 2; i++)
        if (a->weight.value.at[i] != b->weight.value.at[i])
            return false;
    return a->italic == b->italic && slice_equal(a->source, b->source);
}

static struct font_face_decl_list loader_merge_sorted_faces(struct font_face_decl_list faces) {
    struct font_face_decl_list sorted = COPY(faces);
    SORT(&sorted, loader_merge_face_order);
    return sorted;
}

// Two declarations of one family are alike when they name it and hold the same faces.
static bool loader_merge_fonts_alike(const struct font_decl *prior, const struct font_decl *font) {
    if (!slice_equal(prior->name, font->name))
        return false;
    struct font_face_decl_list a = loader_merge_sorted_faces(prior->faces);
    struct font_face_decl_list b = loader_merge_sorted_faces(font->faces);
    if (a.count != b.count)
        return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!loader_merge_face_equal(&a.at[i], &b.at[i]))
            return false;
    return true;
}

static bool loader_merge_font_listed(struct font_decl_list fonts, const struct font_decl *font) {
    EACH (prior, fonts)
        if (loader_merge_fonts_alike(prior, font))
            return true;
    return false;
}

static bool loader_merge_sound_listed(struct sound_decl_list sounds, struct slice source) {
    EACH (prior, sounds)
        if (slice_equal(prior->source, source))
            return true;
    return false;
}

// Give every declaration its program-unique name (D4), rewrite each
// file through its own scope (D1, D5), and merge the files into the one
// `File` every later pass reads. Keep the scopes for module event attributes.
// `dial` says that `dial(…)` in a file that declares none reads the
// design.
// sources.rs:1057-1302
bool loader_scope(struct loader *self, bool dial, struct ast_file_syntax_scope_scope_list_pair *out,
                  struct compile_error_list *error) {
    if (!self->imports.some && !loader_prepare_members(self, error))
        return false;
    if (self->units.count == 1) {
        struct sources_unit *popped = POP(&self->units);
        struct ast_file file = popped->file;
        loader_vars(self, &file);
        self->sources.motion =
            motion_substitute(&file, self->motion, self->vars.some ? &self->vars.value : nullptr);
        struct syntax_error err;
        if (!clock_resolve_clock_timelines(&file, &err))
            return loader_refuse_one(err, error);
        file.uses.count = 0;
        struct syntax_scope_scope_list scopes = {};
        PUSH(&scopes, syntax_scope_scope_default());
        *out = (struct ast_file_syntax_scope_scope_list_pair){file, scopes};
        return true;
    }
    struct ast_file_ref_list files = {};
    EACH (unit, self->units)
        PUSH(&files, &unit->file);
    struct syntax_error style_err;
    if (!sizing_check_style_name(files, &style_err))
        return loader_refuse_one(style_err, error);
    struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option taken_imports =
        TAKE(&self->imports);
    struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair imports;
    if (taken_imports.some && taken_imports.value.first.count == self->units.count)
        imports = taken_imports.value;
    else if (!loader_import_scopes(self, &imports, error))
        return false;
    struct scope_kind_slice_pair_slice_map_list unique = imports.first;
    struct syntax_scope_scope_list scopes = imports.second;
    struct scope_kind_slice_pair_elsewhere_map *elsewhere = BOX(loader_declared_elsewhere(self, unique));
    struct scope_kind_slice_pair_list_list declared = {};
    EACH (unit, self->units)
        PUSH(&declared, helpers_declarations(&unit->file));
    self->declared = declared;
    // Every file's references to names it does not see, refused together.
    struct loader_missing_list missing = {};
    struct compile_error_list refused = {};
    struct slice_size_slice_pair_list_map foreign_shapes = {};
    for (size_t index = 0; index < self->units.count; index++) {
        const struct sources_unit *unit = &self->units.at[index];
        struct slice path = self->sources.paths.at[index];
        struct slice_option stripped = path_strip_prefix(path, self->app_root);
        struct slice shown = stripped.some ? stripped.value : path;
        EACH (s, unit->file.shapes) {
            const struct slice *unique_name = loader_unique_call(unique.at[index], s->name);
            struct slice generated = unique_name ? *unique_name : s->name;
            for (uint32_t k = 0; k < 2; k++) {
                struct slice name = k ? generated : s->name;
                struct size_slice_pair_list *owners =
                    slice_size_slice_pair_list_map_entry(&foreign_shapes, name, nullptr);
                PUSH(owners, {index, shown});
            }
        }
    }
    struct slice_size_slice_pair_list_map *foreign = BOX(foreign_shapes);
    struct slice_set shapes = {};
    struct slice_set modules = {};
    struct slice_set data_bindings = {};
    for (size_t u = 0; u < self->units.count; u++) {
        const struct ast_file *file = &self->units.at[u].file;
        EACH (s, file->shapes)
            loader_add_unique_call(&shapes, unique.at[u], s->name);
        EACH (e, file->enums)
            loader_add_unique_call(&shapes, unique.at[u], e->name);
        const struct v_next_syntax *vnext = name_spans_vnext(&file->names);
        if (vnext)
            EACH (vocab, vnext->enum_vocabs)
                loader_add_unique_call(&shapes, unique.at[u], vocab->key);
        EACH (m, file->modules)
            loader_add_unique_call(&modules, unique.at[u], m->name);
        EACH (d, ast_file_data_decls(file)) {
            slice_set_add(&data_bindings, d->name);
            loader_add_unique_call(&data_bindings, unique.at[u], d->name);
        }
    }
    struct slice_set *shapes_shared = BOX(shapes);
    struct slice_set *modules_shared = BOX(modules);
    struct slice_set *data_shared = BOX(data_bindings);
    struct slice_set *sized = BOX(uses_sized_components(self->units, unique));
    struct slice_set *builtin_types = BOX(helpers_builtin_types());
    // @ref LLP 1121 D3 — the design's duration and easing tokens are
    // written into each motion row before scoping reads an animation's
    // keyframes name (the root's design, the app's).
    struct slice_slice_pair_list motion = TAKE(&self->motion);
    struct sources_unit_list units = TAKE(&self->units);
    for (size_t u = 0; u < units.count; u++) {
        loader_vars(self, &units.at[u].file);
        struct motion_site_list sites =
            motion_substitute(&units.at[u].file, motion, self->vars.some ? &self->vars.value : nullptr);
        EXTEND(&self->sources.motion, sites);
    }
    self->units = units;
    for (size_t index = 0; index < self->units.count; index++) {
        struct sources_unit *unit = &self->units.at[index];
        struct syntax_scope_scope *scope = &scopes.at[index];
        scope->unit = index;
        scope->elsewhere = elsewhere;
        scope->foreign_shapes = foreign;
        scope->shapes = shapes_shared;
        scope->modules = modules_shared;
        scope->data_bindings = data_shared;
        scope->sized = sized;
        scope->builtin_types = builtin_types;
        struct slice_slice_pair_list aliases = {};
        EACH (e, scope->names)
            if (e->key.first == SCOPE_KIND_DECORATION)
                PUSH(&aliases, {e->key.second, e->value});
        SORT(&aliases, slice_slice_pair_order);
        u32_slice_slice_pair_list_map_put(&unit->file.decoration_scopes, (uint32_t)index, aliases);
        struct slice_slice_pair_list atoms = {};
        EACH (e, scope->names)
            if (e->key.first == SCOPE_KIND_ATOM)
                PUSH(&atoms, {e->key.second, e->value});
        SORT(&atoms, slice_slice_pair_order);
        u32_slice_slice_pair_list_map_put(&unit->file.atom_scopes, (uint32_t)index, atoms);
        struct slice_slice_pair_list calls = {};
        EACH (e, scope->names)
            if (e->key.first == SCOPE_KIND_CALL && !slice_equal(e->key.second, e->value))
                PUSH(&calls, {e->key.second, e->value});
        SORT(&calls, slice_slice_pair_order);
        u32_slice_slice_pair_list_map_put(&unit->file.call_scopes, (uint32_t)index, calls);
        struct syntax_error err;
        if (!scope_rescope(&unit->file, scope, &err))
            return loader_refuse_one(err, error);
        // Refusals that are no `use` line's to fix, reported with the rest.
        struct syntax_error_list taken_refused = TAKE(&scope->refused);
        EACH (refusal, taken_refused)
            PUSH(&refused, compile_error_from_syntax_error(*refusal));
        struct scope_missing_list misses = TAKE(&scope->missing);
        RETAIN(m, &misses, !(dial && m->kind == SCOPE_KIND_CALL && slice_is(m->name, "dial")));
        if (misses.count) {
            struct scope_missing_elsewhere_pair_list found = {};
            EACH (m, misses) {
                const struct elsewhere *e = syntax_scope_scope_elsewhere(scope, m->kind, m->name);
                if (!e)
                    UNREACHABLE("a missing name is another file's");
                PUSH(&found, {*m, *e});
            }
            PUSH(&missing, {index, found});
            continue;
        }
        struct slice_slice_map timelines = {};
        EACH (e, scope->names)
            if (e->key.first == SCOPE_KIND_TIMELINE)
                slice_slice_map_put(&timelines, e->key.second, e->value);
        if (!clock_resolve_clock_timelines_in(&unit->file, timelines, &err))
            return loader_refuse_one(err, error);
    }
    if (missing.count || refused.count) {
        // Only the edges a fix would write: one declarer, no clash, a
        // specifier that reaches it.
        struct size_size_pair_list proposed = {};
        EACH (entry, missing)
            EACH (pair, entry->found)
                if (loader_proposable(self, entry->unit, pair))
                    PUSH(&proposed, {entry->unit, pair->second.unit});
        self->proposed = proposed;
        struct use_fix_list fixes = {};
        EACH (entry, missing)
            PUSH(&fixes, loader_use_fix(self, entry->unit, entry->found));
        self->fixes = fixes;
        struct compile_error_list errors = {};
        EACH (fix, self->fixes)
            PUSH(&errors, compile_error_clone(&fix->error));
        EXTEND(&errors, refused);
        *error = errors;
        return false;
    }
    for (size_t u = 1; u < self->units.count; u++) {
        const struct source_decl *s = FIRST(self->units.at[u].file.sources);
        if (s) {
            struct slice why = format("`source {}` is declared outside the app's root file: a declared "
                                      "source is `app.contract`'s, as its resources are",
                                      s->name);
            *error = LIST_OF(struct compile_error_list,
                             helpers_name_error(TEXT("contract-source-root"), why, s->span));
            return false;
        }
    }
    struct slice_set shared = {};
    // Leave records for optional map layers out of plans that never name them.
    const struct package_view *map = sources_sources_map_view(&self->sources);
    bool imports_maps = false;
    EACH (origin, self->sources.origins)
        if (origin->kind == RESOLVE_ORIGIN_PINNED && slice_equal(origin->pinned, MAPS_PACKAGE_ID))
            imports_maps = true;
    bool points = imports_maps
                  && loader_layer_used(self, map, TEXT("map-points"), TEXT("points"),
                                       LIST_OF(struct slice_list, TEXT("MapPoints"), TEXT("MapFilter")));
    bool user = imports_maps
                && loader_layer_used(self, map, TEXT("map-user"), TEXT("users"),
                                     LIST_OF(struct slice_list, TEXT("MapUser")));
    size_t origin_count =
        self->units.count < self->sources.origins.count ? self->units.count : self->sources.origins.count;
    for (size_t u = 0; u < origin_count; u++) {
        const struct resolve_origin *origin = &self->sources.origins.at[u];
        struct sources_unit *unit = &self->units.at[u];
        if (origin->kind != RESOLVE_ORIGIN_PINNED)
            continue;
        if (slice_equal(origin->pinned, MAPS_PACKAGE_ID))
            RETAIN(s, &unit->file.shapes, loader_maps_shape_kept(s->name, points, user));
        if (slice_starts(origin->pinned, TEXT("local/")))
            RETAIN(s, &unit->file.shapes, slice_set_add(&shared, s->name));
    }
    loader_splice_members(self);
    struct ast_file merged = loader_merge(self);
    *out = (struct ast_file_syntax_scope_scope_list_pair){merged, scopes};
    return true;
}

// sources.rs:1304-1401
struct ast_file loader_merge(struct loader *self) {
    struct size_option primary = loader_primary_component_unit(self);
    size_t first = primary.some ? primary.value : self->units.count;
    struct ast_file_list files = {};
    EACH (unit, self->units)
        PUSH(&files, unit->file);
    self->units = (struct sources_unit_list){};
    if (!files.count)
        panic(TEXT("index out of bounds: the len is 0 but the index is 0"));
    struct ast_file *root = &files.at[0];
    struct name_spans names = {};
    EACH (file, files) {
        struct name_spans taken = TAKE(&file->names);
        uint32_t duplicate;
        if (!name_spans_extend(&names, taken, &duplicate))
            UNREACHABLE("loader assigns distinct source IDs");
    }
    // Fonts stay app-global, as `@font-face` is (D6): one family declared
    // alike in two files is one; declared differently, lowering refuses it.
    struct font_decl_list fonts = {};
    EACH (file, files) {
        struct font_decl_list taken = TAKE(&file->fonts);
        EACH (font, taken)
            if (!loader_merge_font_listed(fonts, font))
                PUSH(&fonts, *font);
    }
    // A module's `sound` lines join its user's (LLP 1096 D1), one per path.
    struct sound_decl_list sounds = {};
    EACH (file, files) {
        struct sound_decl_list taken = TAKE(&file->sounds);
        EACH (sound, taken)
            if (!loader_merge_sound_listed(sounds, sound->source))
                PUSH(&sounds, *sound);
    }
    struct ast_shape_decl_list shapes = {};
    EACH (file, files)
        EXTEND(&shapes, TAKE(&file->shapes));
    struct ast_enum_decl_list enums = {};
    EACH (file, files)
        EXTEND(&enums, TAKE(&file->enums));
    struct style_decl_list styles = {};
    EACH (file, files)
        EXTEND(&styles, TAKE(&file->styles));
    struct style_decl_list decorations = {};
    EACH (file, files)
        EXTEND(&decorations, TAKE(&file->decorations));
    struct u32_slice_slice_pair_list_map decoration_scopes = {};
    EACH (file, files)
        EACH (entry, TAKE(&file->decoration_scopes))
            u32_slice_slice_pair_list_map_put(&decoration_scopes, entry->key, entry->value);
    struct style_decl_list atoms = {};
    EACH (file, files)
        EXTEND(&atoms, TAKE(&file->atoms));
    struct u32_slice_slice_pair_list_map atom_scopes = {};
    EACH (file, files)
        EACH (entry, TAKE(&file->atom_scopes))
            u32_slice_slice_pair_list_map_put(&atom_scopes, entry->key, entry->value);
    struct u32_slice_slice_pair_list_map call_scopes = {};
    EACH (file, files)
        EACH (entry, TAKE(&file->call_scopes))
            u32_slice_slice_pair_list_map_put(&call_scopes, entry->key, entry->value);
    struct keyframes_decl_list keyframes = {};
    EACH (file, files)
        EXTEND(&keyframes, TAKE(&file->keyframes));
    struct timeline_decl_list timelines = {};
    EACH (file, files)
        EXTEND(&timelines, TAKE(&file->timelines));
    // CSS `@color-profile`s are global by name too (LLP 1100 D3).
    struct color_profile_decl_list color_profiles = {};
    EACH (file, files)
        EXTEND(&color_profiles, TAKE(&file->color_profiles));
    struct fn_decl_list fns = {};
    EACH (file, files)
        EXTEND(&fns, TAKE(&file->fns));
    struct module_decl_list modules = {};
    EACH (file, files)
        EXTEND(&modules, TAKE(&file->modules));
    struct slice_slice_slice_list_map_shared_map view_events = {};
    EACH (file, files)
        EACH (entry, TAKE(&file->view_events))
            slice_slice_slice_list_map_shared_map_put(&view_events, entry->key, entry->value);
    struct ast_file_list tail = SUBLIST(files, first, files.count);
    struct ast_file merged = {
        .names = names,
        // The app's theme is its root file's (LLP 1095 D4).
        .routes = TAKE(&root->routes),
        .tests = TAKE(&root->tests),
        .properties = TAKE(&root->properties),
        .launch = TAKE(&root->launch),
        .fonts = fonts,
        .sounds = sounds,
        .shapes = shapes,
        .enums = enums,
        .styles = styles,
        .decorations = decorations,
        .decoration_scopes = decoration_scopes,
        .atoms = atoms,
        .atom_scopes = atom_scopes,
        .call_scopes = call_scopes,
        .keyframes = keyframes,
        .timelines = timelines,
        .color_profiles = color_profiles,
        .theme = TAKE(&root->theme),
        .fns = fns,
        // A declared source is the root file's (LLP 1162.001 D1).
        .sources = TAKE(&root->sources),
        .modules = modules,
        .view_events = view_events,
        // Each block is spliced into its component (LLP 1091.002 D4).
        .components = load_take_components(&tail),
    };
    return merged;
}
