// contract/cli/src/sources/platform.rs
#include "../driver.h"

static bool loader_resolve_line(struct loader *self, struct slice spec, struct slice dir,
                                const struct resolve_origin *from, struct unreadable_option *unreadable,
                                struct resolve_resolved *out, struct slice_slice_pair *error);

static bool diagnostic_of_manifest(const struct preflight_diagnostic *issue) {
    return issue->pointer.length > 0;
}

// Whether `other` in `diagnostics` has the same code, pointer and name as `issue`.
static bool diagnostic_same_key(const struct preflight_diagnostic *issue,
                                const struct preflight_diagnostic_list *diagnostics) {
    for (uint32_t i = 0; i < diagnostics->count; i++) {
        const struct preflight_diagnostic *other = &diagnostics->at[i];
        bool same_name = issue->name.some == other->name.some
                         && (!issue->name.some || slice_equal(issue->name.value, other->name.value));
        if (slice_equal(issue->code, other->code) && slice_equal(issue->pointer, other->pointer) && same_name)
            return true;
    }
    return false;
}

// The refusal of a `use` line, named by the line.
static struct compile_error_list loader_refuse_use(const struct loader *self, const struct use_decl *u,
                                                   struct slice_slice_pair refusal,
                                                   const struct resolve_origin *from,
                                                   struct unreadable_option unreadable) {
    struct compile_error error =
        helpers_use_error(refusal.first, format("{}: {}", helpers_described(u), refusal.second), u);
    return loader_reference_error(self, error, from, unreadable);
}

// platform.rs:52-55
bool entry_calls_leaves_out(const struct entry_calls *self) {
    if (!self->run.some)
        return false;
    EACH (call, self->written)
        if (!slice_syntax_span_map_has(self->run.value, call->key))
            return true;
    return false;
}

// platform.rs:59-62
bool loader_chooses_by_platform(const struct loader *self) {
    EACH (unit, self->units)
        EACH (use, unit->file.uses)
            if (use->by_platform)
                return true;
    return false;
}

// platform.rs:67-112
void loader_keep_unused_everywhere(struct loader *self, const struct driver_sources_platform_entry *entry,
                                   const struct manifest *manifest, struct slice_set *unused) {
    struct slice_option target = TAKE(&self->cx->page_target);
    // The page's own target first (none), then each module target.
    for (uint32_t i = 0; i <= MODULE_TARGETS.count; i++) {
        if (unused->count == 0)
            break;
        struct slice_option other = {};
        if (i > 0)
            other = (struct slice_option){true, MODULE_TARGETS.at[i - 1]};
        bool same = other.some == target.some && (!other.some || slice_equal(other.value, target.value));
        if (same)
            continue;
        self->cx->page_target = other;
        struct declaration_files files = TAKE(&self->declaration_files);
        struct slice path = entry->path;
        struct loader loader = loader_new(self->cx, entry->root, entry->path, path, entry->src, entry->key);
        struct slice_option boundary = files.boundary;
        files.boundary = (struct slice_option){true, entry->root};
        loader.manifest_root = self->manifest_root;
        loader.declaration_files = files;
        // Refusals of the target itself do not change what its files use.
        struct entry_calls calls = loader_load_for_admission(
            &loader, entry->key, entry->src, bool_slice_list_pair_clone(&entry->roots), entry->data_module,
            manifest, (struct slice_option){});
        if (loader_complete(&loader)) {
            struct size_package_use_pair_list packages = loader_packages(&loader, &calls);
            EACH (found, packages)
                slice_set_remove(unused, found->second.name);
        } else {
            unused->count = 0;
        }
        loader_observe_paths(&loader);
        files = TAKE(&loader.declaration_files);
        files.boundary = boundary;
        self->declaration_files = files;
    }
    self->cx->page_target = target;
}

// platform.rs:118-166
void loader_keep_refusals_of_hosts(struct loader *self, const struct driver_sources_platform_entry *entry,
                                   struct slice app, struct manifest_ref_slice_u8_list_triple arg3,
                                   bool check_watch, struct preflight_diagnostic_list *diagnostics) {
    struct slice_list hosts = preflight_selected_targets(&arg3.first->json, (struct slice_option){});
    bool any_manifest = false;
    EACH (issue, *diagnostics)
        if (diagnostic_of_manifest(issue))
            any_manifest = true;
    if (!hosts.count || !any_manifest)
        return;
    struct preflight_diagnostic_list refused = {};
    bool leaves_out_calls = false;
    for (uint32_t i = 0; i < hosts.count; i++) {
        struct slice host = hosts.at[i];
        self->cx->page_target = (struct slice_option){true, host};
        struct slice file = entry->path;
        struct loader loader = loader_new(self->cx, entry->root, entry->path, file, entry->src, entry->key);
        loader.manifest_root = self->manifest_root;
        struct manifest_slice_preflight_diagnostic_list_u8_list_tuple document = {
            manifest_clone(arg3.first), arg3.second, {}, u8_list_clone(arg3.third)};
        struct preflight_diagnostic_list found = loader_admit_document(
            &loader, app, entry->key, (struct slice_option){true, entry->src}, entry->data_module,
            (struct slice_option){true, host}, document, (struct package_use_list){}, false, check_watch);
        leaves_out_calls |= loader.leaves_out_calls;
        loader_observe_paths(&loader);
        EXTEND(&refused, found);
    }
    self->cx->page_target = (struct slice_option){};
    if (!leaves_out_calls)
        return;
    RETAIN(issue, &refused, diagnostic_of_manifest(issue) && diagnostic_same_key(issue, diagnostics));
    RETAIN(issue, diagnostics, !diagnostic_of_manifest(issue));
    EXTEND(diagnostics, refused);
}

// platform.rs:171-218
struct ast_component_list_ast_component_option_pair_list_option loader_selected_components(
    const struct loader *self, struct slice target, struct size_size_pair_set whole,
    struct slice_list started) {
    const struct slice_list known = PLATFORMS;
    struct ast_file_ref_list refs = {};
    for (uint32_t i = 0; i < self->units.count; i++)
        PUSH(&refs, &self->units.at[i].file);
    if (!platform_arms_compares_platform(refs, target, known))
        return (struct ast_component_list_ast_component_option_pair_list_option){};
    struct ast_file_list files = {};
    EACH (file, refs)
        PUSH(&files, ast_file_clone(*file));
    for (uint32_t host = 0; host < self->units.count; host++) {
        EACH (part, self->units.at[host].parts) {
            struct ast_component_option block = ast_component_option_clone(files.at[part->unit].members);
            if (!block.some)
                continue;
            struct ast_component *owner = &files.at[host].components.at[part->component];
            struct splice at = splice_after(owner);
            members_splice(owner, at, block.value);
        }
    }
    if (!platform_arms_select_platform_files(&files, target, known, started))
        return (struct ast_component_list_ast_component_option_pair_list_option){};
    // Each block calls by the names of its own file.
    for (uint32_t host = 0; host < self->units.count; host++) {
        EACH (part, self->units.at[host].parts) {
            struct ast_component *owner = &files.at[host].components.at[part->component];
            size_t unit = part->unit;
            RETAIN(resource, &owner->resources, (size_t)resource->span.source_id != unit);
            struct ast_action_list actions = TAKE(&owner->actions);
            struct ast_action_list block = {}, own = {};
            EACH (action, actions) {
                if ((size_t)action->span.source_id == unit)
                    PUSH(&block, *action);
                else
                    PUSH(&own, *action);
            }
            owner->actions = own;
            if (files.at[unit].members.some)
                files.at[unit].members.value.actions = block;
        }
    }
    EACH (pair, whole) {
        size_t unit = pair->first;
        size_t index = pair->second;
        const struct sources_unit *written = &self->units.at[unit];
        files.at[unit].components.at[index] = ast_component_clone(&written->file.components.at[index]);
        EACH (part, written->parts)
            if (part->component == index)
                files.at[part->unit].members =
                    ast_component_option_clone(self->units.at[part->unit].file.members);
    }
    struct ast_component_list_ast_component_option_pair_list declared = {};
    EACH (file, files)
        PUSH(&declared,
             ((struct ast_component_list_ast_component_option_pair){file->components, file->members}));
    return (struct ast_component_list_ast_component_option_pair_list_option){true, declared};
}

// platform.rs:220-225
void loader_exchange(struct loader *self,
                     struct ast_component_list_ast_component_option_pair_list *declared) {
    for (uint32_t i = 0; i < self->units.count && i < declared->count; i++) {
        SWAP(&self->units.at[i].file.components, &declared->at[i].first);
        SWAP(&self->units.at[i].file.members, &declared->at[i].second);
    }
}

// platform.rs:228-238
struct size_package_use_pair_list loader_packages(const struct loader *self,
                                                  const struct entry_calls *calls) {
    struct size_package_use_pair_list written = loader_called_packages(self, calls->written);
    if (!calls->run.some)
        return written;
    struct size_package_use_pair_list run = loader_called_packages(self, calls->run.value);
    struct size_package_use_pair_list kept = {};
    for (uint32_t i = 0; i < run.count && i < written.count; i++) {
        if (run.at[i].second.operations.count > 0 || written.at[i].second.operations.count == 0)
            PUSH(&kept, run.at[i]);
    }
    return kept;
}

// platform.rs:241-252
struct slice_set loader_packages_elsewhere(const struct loader *self, const struct entry_calls *calls) {
    struct slice_set elsewhere = {};
    if (!calls->run.some)
        return elsewhere;
    struct size_package_use_pair_list run = loader_packages(self, calls);
    struct size_package_use_pair_list written = loader_called_packages(self, calls->written);
    EACH (w, written) {
        bool used = false;
        EACH (r, run)
            if (r->first == w->first)
                used = true;
        if (!used)
            slice_set_add(&elsewhere, w->second.name);
    }
    return elsewhere;
}

// platform.rs:254-274
static bool loader_resolve_line(struct loader *self, struct slice spec, struct slice dir,
                                const struct resolve_origin *from, struct unreadable_option *unreadable,
                                struct resolve_resolved *out, struct slice_slice_pair *error) {
    struct resolve_inputs inputs = {
        .policy = self->cx->policy.some ? &self->cx->policy.value : nullptr,
        .contract_overlays = {true, self->cx->contract_overlays},
    };
    return resolve_reading_in(inputs, spec, dir, from, self->app_root, &self->sources.consulted,
                              self->declaration_files.boundary.some, unreadable, out, error);
}

// platform.rs:278-322
bool loader_select(struct loader *self, const struct use_decl *u, struct slice dir,
                   const struct resolve_origin *from, struct platform_selected *out,
                   struct compile_error_list *error) {
    struct unreadable_option unreadable = {};
    struct resolve_resolved named = {};
    struct slice_slice_pair refusal = {};
    if (!loader_resolve_line(self, u->path, dir, from, &unreadable, &named, &refusal)) {
        *error = loader_refuse_use(self, u, refusal, from, unreadable);
        return false;
    }
    struct slice_option target = self->cx->page_target;
    struct slice_option sibling = {};
    if (target.some && u->by_platform && slice_list_has(MODULE_TARGETS, target.value)) {
        struct slice stem = {};
        if (slice_strip_suffix(u->path, TEXT(".contract"), &stem))
            sibling = (struct slice_option){true, format("{}.{}.contract", stem, target.value)};
    }
    if (!sibling.some) {
        *out = (struct platform_selected){.resolved = named, .specifier = u->path};
        return true;
    }
    struct resolve_resolved resolved = {};
    struct slice_slice_pair second = {};
    if (loader_resolve_line(self, sibling.value, dir, from, &unreadable, &resolved, &second)) {
        *out = (struct platform_selected){resolved, sibling.value, {true, named}};
        return true;
    }
    if (slice_is(second.first, "contract-use-unreadable")
        && cx_missing_file_key(path_join(dir, sibling.value)).some) {
        *out = (struct platform_selected){.resolved = named, .specifier = u->path};
        return true;
    }
    *error = loader_refuse_use(self, u, second, from, unreadable);
    return false;
}
