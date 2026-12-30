// contract/cli/src/sources/preflight.rs
#include "../driver.h"

// The unit and component index of each component name, as the program's names give it.
MAP(preflight_components_map, struct slice, struct size_size_pair, slice_order);

// The state of one pass over the calls: the imports, whether the clipboard is written, and the
// units whose `copyText` is their own.
struct operations_scan {
    const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *imports;
    bool clipboard;
    struct size_set aliases;
    bool writes_clipboard;
};

struct clipboard_command {
    bool clipboard;
    bool shadowed;
    bool *writes_clipboard;
};

static void clipboard_command_note(void *context, struct slice name) {
    struct clipboard_command *command = context;
    *command->writes_clipboard |= command->clipboard && slice_is(name, "copyText") && !command->shadowed;
}

// The sources a scope walk found, as calls of their package names in `unit`.
static struct slice_syntax_span_pair_list scoped_sites(
    const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *imports, size_t unit,
    struct slice_syntax_span_map sites) {
    struct slice_syntax_span_pair_list out = {};
    EACH (site, sites) {
        struct slice_syntax_span_pair pair = {preflight_scoped(imports, unit, SCOPE_KIND_CALL, site->key),
                                              site->value};
        PUSH(&out, pair);
    }
    return out;
}

// The calls that one component's sources reach, and whether one of them writes the clipboard.
static struct slice_syntax_span_pair_list operation_sites(struct operations_scan *scan, size_t unit,
                                                          struct ast_component *component) {
    bool shadowed = size_set_has(scan->aliases, unit);
    EACH (action, component->actions)
        shadowed |= slice_is(action->name, "copyText");
    struct clipboard_command command = {scan->clipboard, shadowed, &scan->writes_clipboard};
    struct slice_syntax_span_map sites =
        scope_component_source_sites(component, clipboard_command_note, &command);
    return scoped_sites(scan->imports, unit, sites);
}

// The place of a call as the package's source writes it; none when the call has no place in the program.
static struct slice_syntax_span_pair_option called_place(const struct loader *self,
                                                         const struct syntax_span *at) {
    if (!at || at->line == 0 || at->source_id >= self->units.count)
        return (struct slice_syntax_span_pair_option){};
    const struct syntax_span *written =
        syntax_span_syntax_span_map_get(self->units.at[at->source_id].file.names.sources, *at);
    return (struct slice_syntax_span_pair_option){
        true, {sources_sources_path(&self->sources, *at), written ? *written : *at}};
}

// The packages in the order of their index in the program.
static int package_order(void *context, const void *a, const void *b) {
    const struct size_package_use_pair_list *packages = context;
    size_t left = packages->at[*(const size_t *)a].first;
    size_t right = packages->at[*(const size_t *)b].first;
    return (left > right) - (left < right);
}

// preflight.rs:989-1012
bool loader_load_clipboard_writer(struct loader *self, size_t *out, struct compile_error_list *error) {
    struct slice name = TEXT("@exact/clipboard");
    struct syntax_span span = {};
    struct active_policy *policy = self->cx->policy.some ? &self->cx->policy.value : nullptr;
    struct resolve_resolved resolved = {};
    struct slice_slice_pair refusal = {};
    if (!resolve_within_in(policy, name, self->app_root, &(struct resolve_origin){.kind = RESOLVE_ORIGIN_APP},
                           self->app_root, &self->sources.consulted, true, &resolved, &refusal)) {
        *error = LIST_OF(struct compile_error_list, helpers_name_error(refusal.first, refusal.second, span));
        return false;
    }
    if (resolved.origin.kind != RESOLVE_ORIGIN_PINNED) {
        *error = LIST_OF(
            struct compile_error_list,
            helpers_name_error(TEXT("contract-use-declaration"),
                               TEXT("`copyText` requires the SDK clipboard writer. Import the installed "
                                    "package's write operation to use it."),
                               span));
        return false;
    }
    return loader_load_resolved(self, resolved, package_step_data(name, (struct slice){}),
                                TEXT("the clipboard writer used by `copyText`"), span, out, error);
}

// preflight.rs:1014-1025
struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option loader_admission_scopes(
    struct loader *self) {
    if (self->units.count <= 1)
        return (struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option){};
    struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair imports = {};
    struct compile_error_list errors = {};
    if (loader_import_scopes(self, &imports, &errors))
        return (struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option){true,
                                                                                                 imports};
    EXTEND(&self->edge_errors, errors);
    return (struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option){};
}

// preflight.rs:1028-1032
struct size_option loader_primary_component_unit(const struct loader *self) {
    for (size_t unit = 0; unit < self->units.count; unit++)
        if (self->units.at[unit].file.components.count)
            return (struct size_option){true, unit};
    return (struct size_option){};
}

// preflight.rs:1034-1087
struct size_size_pair_set_size_size_pair_set_pair loader_reached(
    const struct loader *self,
    const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *imports, bool primary,
    struct slice_list names) {
    struct preflight_components_map components = {};
    for (size_t unit = 0; unit < self->units.count; unit++) {
        const struct sources_unit *loaded = &self->units.at[unit];
        for (size_t index = 0; index < loaded->file.components.count; index++) {
            const struct ast_component *component = &loaded->file.components.at[index];
            struct slice key = component->name;
            if (imports) {
                struct slice *unique = scope_kind_slice_pair_slice_map_get(
                    imports->first.at[unit],
                    (struct scope_kind_slice_pair){SCOPE_KIND_COMPONENT, component->name});
                if (unique)
                    key = *unique;
            }
            preflight_components_map_put(&components, key, (struct size_size_pair){unit, index});
        }
    }
    struct size_size_pair_set roots = {};
    EACH (name, names) {
        struct size_size_pair *found = preflight_components_map_get(
            components, preflight_scoped(imports, 0, SCOPE_KIND_COMPONENT, *name));
        if (found)
            size_size_pair_set_add(&roots, *found);
    }
    struct size_option primary_unit = loader_primary_component_unit(self);
    if (primary && primary_unit.some)
        size_size_pair_set_add(&roots, (struct size_size_pair){primary_unit.value, 0});

    struct size_size_pair_list pending = {};
    EACH (root, roots)
        PUSH(&pending, *root);
    struct size_size_pair_set reached = {};
    while (pending.count) {
        struct size_size_pair current = *POP(&pending);
        if (!size_size_pair_set_add(&reached, current))
            continue;
        const struct ast_component *component =
            &self->units.at[current.first].file.components.at[current.second];
        EACH (node, ast_node_walk(component->view)) {
            if ((*node)->kind != AST_NODE_USE)
                continue;
            struct size_size_pair *target = preflight_components_map_get(
                components,
                preflight_scoped(imports, current.first, SCOPE_KIND_COMPONENT, (*node)->use.name));
            if (target)
                PUSH(&pending, *target);
        }
    }
    return (struct size_size_pair_set_size_size_pair_set_pair){roots, reached};
}

// preflight.rs:1089-1187
struct slice_syntax_span_map_bool_pair loader_operations(
    struct loader *self,
    const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *imports,
    struct size_size_pair_set roots, struct size_size_pair_set reached, bool clipboard) {
    struct slice_syntax_span_map calls = {};
    struct operations_scan scan = {.imports = imports, .clipboard = clipboard};
    if (!clipboard && !self->package_metadata.count)
        return (struct slice_syntax_span_map_bool_pair){calls, false};
    if (!self->units.count)
        return (struct slice_syntax_span_map_bool_pair){calls, false};

    // The entry's routes are its own only while its sources are walked.
    struct sources_unit *entry = &self->units.at[0];
    struct ast_file routing = {};
    routing.routes = TAKE(&entry->file.routes);
    struct slice_syntax_span_map entry_sites = scope_source_sites(&routing);
    entry->file.routes = routing.routes;
    preflight_first(&calls, scoped_sites(imports, 0, entry_sites));

    struct slice_set events = {};
    for (size_t unit = 0; unit < self->units.count; unit++) {
        EACH (module, self->units.at[unit].file.modules) {
            if (module->kind == MODULE_DECL_MODULE_KIND_EVENT)
                slice_set_add(&events, preflight_scoped(imports, unit, SCOPE_KIND_CALL, module->name));
        }
    }
    for (size_t unit = 0; unit < self->units.count; unit++)
        if (clipboard && loader_names_module(self, unit, TEXT("copyText")))
            size_set_add(&scan.aliases, unit);

    EACH (pair, reached) {
        struct sources_unit *loaded = &self->units.at[pair->first];
        struct ast_component *component = &loaded->file.components.at[pair->second];
        preflight_first(&calls, operation_sites(&scan, pair->first, component));

        // A canvas draws with a package's surface.
        EACH (node, ast_node_walk(component->view)) {
            const struct ast_node *element = *node;
            if (element->kind != AST_NODE_ELEMENT || !slice_is(element->element.tag, "canvas"))
                continue;
            EACH (attr, element->element.attrs) {
                if (!slice_is(attr->name, "surface") || attr->value.kind != EXPR_CALL)
                    continue;
                struct slice name =
                    preflight_scoped(imports, pair->first, SCOPE_KIND_CALL, attr->value.call.name);
                if (!slice_equal(name, SHADER))
                    continue;
                bool fresh;
                struct syntax_span *span = slice_syntax_span_map_entry(&calls, name, &fresh);
                if (fresh)
                    *span = attr->value.call.span;
            }
        }

        if (size_size_pair_set_has(roots, *pair) && events.count) {
            struct slice_syntax_span_pair_list sites = {};
            EACH (attr, module_events_outer_event_names(component)) {
                struct slice name = preflight_scoped(imports, pair->first, SCOPE_KIND_CALL, *attr);
                if (slice_set_has(events, name))
                    PUSH(&sites, ((struct slice_syntax_span_pair){name, (struct syntax_span){}}));
            }
            preflight_first(&calls, sites);
        }

        struct size_list members = {};
        EACH (part, loaded->parts) {
            if (part->component == pair->second)
                PUSH(&members, part->unit);
        }
        EACH (member, members) {
            struct sources_unit *member_unit = &self->units.at[*member];
            if (member_unit->file.members.some)
                preflight_first(&calls, operation_sites(&scan, *member, &member_unit->file.members.value));
        }
    }
    return (struct slice_syntax_span_map_bool_pair){calls, scan.writes_clipboard};
}

// preflight.rs:1189-1242
struct saved_package_list loader_package_records(const struct loader *self,
                                                 struct size_package_use_pair_list packages,
                                                 struct size_web_provider_slice_result_map providers) {
    struct size_list order = {};
    for (size_t position = 0; position < packages.count; position++)
        PUSH(&order, position);
    SORT_WITH(&order, package_order, &packages);

    struct saved_package_list records = {};
    EACH (position, order) {
        const struct size_package_use_pair *entry = &packages.at[*position];
        const struct package_use *package = &entry->second;
        struct saved_package saved = {};
        saved.name = package->name;
        saved.digest = self->sources.digests.at[entry->first];
        EACH (operation, package->operations)
            slice_set_add(&saved.operations, operation->key);
        EACH (module, self->units.at[entry->first].file.modules) {
            if (module->kind == MODULE_DECL_MODULE_KIND_EVENT
                && slice_slice_syntax_span_pair_option_map_has(package->operations, module->declared))
                slice_slice_pair_set_add(&saved.events,
                                         (struct slice_slice_pair){module->package, module->declared});
        }
        saved.path = loader_package_path(self, entry->first);
        struct endorsed_list *endorsed = size_endorsed_list_map_get(self->sources.endorsed, entry->first);
        if (endorsed) {
            EACH (implementation, *endorsed)
                slice_slice_map_put(&saved.implementations, implementation->subpath, implementation->digest);
        }
        struct web_provider_slice_result *provider =
            size_web_provider_slice_result_map_get(providers, entry->first);
        if (provider && provider->ok)
            saved.web_provider =
                (struct provider_identity_option){true, web_provider_identity(&provider->value)};
        if (provider)
            saved.selected_provider =
                (struct web_provider_slice_result_option){true, web_provider_slice_result_clone(provider)};
        EACH (module, self->units.at[entry->first].file.modules) {
            struct slice_option owner = module_targets_operation_owner(module->substitute);
            if (owner.some) {
                saved.owner = owner;
                break;
            }
        }
        PUSH(&records, saved);
    }
    return records;
}

// preflight.rs:1244-1285
void loader_check_local_tags(struct loader *self, const struct manifest *manifest) {
    if (!self->imports.some)
        return;
    const struct syntax_scope_scope_list *scopes = &self->imports.value.second;
    bool local_view = false;
    EACH (view, self->sources.views)
        local_view |= slice_starts(view->value.package, TEXT("local/"));
    if (!local_view)
        return;
    struct slice_list legacy = {};
    struct slice roster_error = {};
    if (!native_roster(manifest, &legacy, &roster_error))
        legacy = (struct slice_list){};
    for (uint32_t unit = 0; unit < self->units.count; unit++) {
        struct ast_file *file = &self->units.at[unit].file;
        const struct syntax_scope_scope *scope = &scopes->at[unit];
        EACH (tag_span, native_module_tags(file)) {
            struct slice tag = tag_span->first;
            struct slice *binding = scope_kind_slice_pair_slice_map_get(
                scope->names, (struct scope_kind_slice_pair){SCOPE_KIND_COMPONENT, tag});
            struct slice bound = binding ? *binding : tag;
            const struct package_view *view = slice_package_view_map_get(self->sources.views, bound);
            if (!view || !slice_starts(view->package, TEXT("local/")))
                continue;
            struct slice why = {};
            if (!binding)
                why = format("`{}` is a generated tag. Import the view by its declared name.", tag);
            else if (slice_list_has(legacy, tag)
                     || (!slice_equal(tag, bound) && slice_package_view_map_has(self->sources.views, tag)))
                why = format("`{}` already names another view. Rename the import with `as`.", tag);
            else
                continue;
            struct compile_error refusal =
                helpers_name_error(TEXT("contract-use-view-tag"), why, tag_span->second);
            PUSH(&self->edge_errors, sources_sources_resolve(&self->sources, refusal));
        }
    }
}

// preflight.rs:1289-1325
void loader_refuse_calls_beside_collection(const struct loader *self, struct size_package_use_pair_list own,
                                           struct slice host, struct issues *issues) {
    EACH (owner, own) {
        const struct package_use *reader = &owner->second;
        EACH (m, self->units.at[owner->first].file.modules) {
            struct slice name = m->declared;
            struct slice_option request = local_request_slice(m->request);
            if (!request.some)
                continue;
            bool linked = local_links_call(reader->name, request.value, name, host);
            bool refused =
                reader->metadata && package_requirements_refuses(reader->metadata, request.value, host);
            if (m->kind == MODULE_DECL_MODULE_KIND_SURFACE
                || !lowered_answers_in_tests(reader->name, name, m->request)
                || !slice_slice_syntax_span_pair_option_map_has(reader->operations, name) || refused
                || (linked && slice_is(host, "linux"))
                || refusals_call_refusal(reader->name, name, host).some)
                continue;
            if (linked) {
                preflight_needs_standalone(issues, name, reader->name, host, TEXT("collections"));
                continue;
            }
            issues_named(
                issues, TEXT("contract-module-target-unsupported"), TEXT("/packages"), reader->name,
                format(
                    "Remove {} from {} for `{}` or choose a supported target. Contract cannot call it on {}.",
                    name, reader->name, host, host));
        }
    }
}

// preflight.rs:1327-1379
struct size_package_use_pair_list loader_called_packages(const struct loader *self,
                                                         struct slice_syntax_span_map calls) {
    struct size_package_use_pair_list out = {};
    EACH (requirement, self->package_metadata) {
        size_t index = requirement->key;
        const struct resolve_origin *origin = &self->sources.origins.at[index];
        struct slice name = {};
        if (origin->kind == RESOLVE_ORIGIN_PINNED)
            name = origin->pinned;
        else if (origin->kind == RESOLVE_ORIGIN_PACKAGE)
            name = origin->package.name;
        else
            continue;
        const struct package_requirements *metadata =
            requirement->value.some ? &requirement->value.value : nullptr;
        struct slice_slice_syntax_span_pair_option_map operations = {};
        EACH (module, self->units.at[index].file.modules) {
            const struct syntax_span *site = nullptr;
            if (self->imports.some) {
                const struct slice *tag = scope_kind_slice_pair_slice_map_get(
                    self->imports.value.first.at[index],
                    (struct scope_kind_slice_pair){SCOPE_KIND_CALL, module->name});
                if (tag)
                    site = slice_syntax_span_map_get(calls, *tag);
            }
            if (!module->imported && !site)
                continue;
            slice_slice_syntax_span_pair_option_map_put(&operations, module->declared,
                                                        called_place(self, site));
        }
        if (self->imports.some) {
            EACH (entry, self->imports.value.first.at[index]) {
                if (entry->key.first != SCOPE_KIND_COMPONENT
                    || !preflight_admits_source(name, TEXT("views"), entry->key.second))
                    continue;
                const struct syntax_span *site = slice_syntax_span_map_get(calls, entry->value);
                if (site)
                    slice_slice_syntax_span_pair_option_map_put(&operations, entry->key.second,
                                                                called_place(self, site));
            }
        }
        struct package_use use = {.name = name, .metadata = metadata, .operations = operations};
        PUSH(&out, ((struct size_package_use_pair){index, use}));
    }
    return out;
}

// Keep the first place of each call.
// preflight.rs:1382-1387
void preflight_first(struct slice_syntax_span_map *calls, struct slice_syntax_span_pair_list sites) {
    EACH (site, sites) {
        bool fresh;
        struct syntax_span *span = slice_syntax_span_map_entry(calls, site->first, &fresh);
        if (fresh)
            *span = site->second;
    }
}

// preflight.rs:1389-1398
struct slice preflight_scoped(
    const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *imports, size_t unit,
    enum scope_kind kind, struct slice name) {
    if (!imports)
        return name;
    struct slice *scoped = scope_kind_slice_pair_slice_map_get(imports->second.at[unit].names,
                                                               (struct scope_kind_slice_pair){kind, name});
    return scoped ? *scoped : name;
}
