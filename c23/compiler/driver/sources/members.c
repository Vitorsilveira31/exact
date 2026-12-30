// contract/cli/src/sources/members.rs
#include "../driver.h"

static bool loader_link_part(struct loader *self, struct slice dir, const struct resolve_origin *from,
                             size_t index, struct size_size_slice_syntax_span_tuple arg4,
                             struct compile_error_list *error);
static bool loader_share_members(struct loader *self, size_t host, size_t component,
                                 struct members_part_list parts, struct compile_error *error);

// The `(component, line, path, span)` of each `members` line, collected before any file loads.
LIST(line_tuple_list, struct size_size_slice_syntax_span_tuple);
// Each file's declarations of a component: its own first, then each members block's.
LIST(declared_by_file, struct slice_bool_syntax_span_triple_list);
// The span of the `members` line that first listed each unit.
MAP(size_syntax_span_map, size_t, struct syntax_span, size_order);

// Adds the names of a component's actions to `out`.
static void add_action_names(struct slice_set *out, const struct ast_component *c) {
    EACH (action, c->actions)
        slice_set_add(out, action->name);
}

// The names a members block shares with its component: the declarations of every file but `skip`,
// except the component's props and injects, each with whether it is an action.
static struct slice_bool_pair_list members_outer(const struct declared_by_file *files, size_t skip,
                                                 struct slice_list props) {
    struct slice_bool_pair_list out = {};
    for (size_t i = 0; i < files->count; i++) {
        if (i == skip)
            continue;
        EACH (decl, files->at[i]) {
            if (slice_list_has(props, decl->first))
                continue;
            struct slice_bool_pair pair = {decl->first, decl->second};
            PUSH(&out, pair);
        }
    }
    return out;
}

// The later line first, so the members of each line keep their place among the component's own.
static int members_part_by_line_descending(const void *a, const void *b) {
    const struct members_part *x = a, *y = b;
    return (x->line > y->line) ? -1 : (x->line < y->line);
}

// members.rs:26-29
struct size_list sources_unit_loads(const struct sources_unit *self) {
    struct size_list out = {};
    EACH (target, self->targets)
        PUSH(&out, *target);
    EACH (part, self->parts)
        PUSH(&out, part->unit);
    return out;
}

// members.rs:34-56
bool loader_link_members(struct loader *self, struct slice path, size_t index,
                         struct compile_error_list *error) {
    struct line_tuple_list lines = {};
    const struct ast_component_list *components = &self->units.at[index].file.components;
    for (size_t c = 0; c < components->count; c++) {
        const struct members_line_list *all = &components->at[c].members.lines;
        for (size_t l = 0; l < all->count; l++) {
            struct size_size_slice_syntax_span_tuple line = {c, l, all->at[l].path, all->at[l].span};
            PUSH(&lines, line);
        }
    }
    struct slice_option parent = path_parent(path);
    struct slice dir = parent.some ? parent.value : (struct slice){};
    struct resolve_origin from = resolve_origin_clone(&self->sources.origins.at[index]);
    EACH (line, lines) {
        size_t depth = self->active.count;
        struct unit_compile_error_list_result linked = {};
        linked.ok = loader_link_part(self, dir, &from, index, *line, &linked.error);
        if (!loader_kept(self, depth, linked, error))
            return false;
    }
    return true;
}

// members.rs:60-103
// Load the file a `members` line of unit `index` names: the listing component's index, the line's
// index among its, its path and span.
static bool loader_link_part(struct loader *self, struct slice dir, const struct resolve_origin *from,
                             size_t index, struct size_size_slice_syntax_span_tuple arg4,
                             struct compile_error_list *error) {
    size_t component = arg4.first, line = arg4.second;
    struct slice written = arg4.third;
    struct syntax_span span = arg4.fourth;
    struct slice described = format("`members \"{}\"`", written);
    bool relative = slice_starts(written, TEXT("./")) || slice_starts(written, TEXT("../"));
    if (!relative || !slice_ends(written, TEXT(".contract"))) {
        struct slice message = format(
            "{}: a members file is a `.contract` file named by a relative path, `./` or `../`", described);
        *error =
            LIST_OF(struct compile_error_list, helpers_name_error(TEXT("contract-use-path"), message, span));
        return false;
    }
    struct unreadable_option unreadable = {};
    struct resolve_inputs inputs = {
        .policy = self->cx->policy.some ? &self->cx->policy.value : nullptr,
        .contract_overlays = {true, self->cx->contract_overlays},
    };
    struct resolve_resolved resolved = {};
    struct slice_slice_pair resolve_error = {};
    if (!resolve_reading_in(inputs, written, dir, from, self->app_root, &self->sources.consulted,
                            self->declaration_files.boundary.some, &unreadable, &resolved, &resolve_error)) {
        struct compile_error refusal =
            helpers_name_error(resolve_error.first, format("{}: {}", described, resolve_error.second), span);
        *error = loader_reference_error(self, refusal, from, unreadable);
        return false;
    }
    struct package_step step = package_step_source(written);
    size_t unit = 0;
    if (!loader_load_resolved(self, resolved, step, described, span, &unit, error))
        return false;
    struct members_part part = {component, line, unit};
    PUSH(&self->units.at[index].parts, part);
    return true;
}

// members.rs:106-117
struct size_size_pair_members_part_list_map loader_hosts(const struct loader *self) {
    struct size_size_pair_members_part_list_map hosts = {};
    for (size_t index = 0; index < self->units.count; index++) {
        EACH (part, self->units.at[index].parts) {
            struct members_part_list *bucket = size_size_pair_members_part_list_map_entry(
                &hosts, (struct size_size_pair){index, part->component}, nullptr);
            PUSH(bucket, *part);
        }
    }
    return hosts;
}

// members.rs:123-182
bool loader_prepare_members(struct loader *self, struct compile_error_list *error) {
    struct compile_error_list errors = {};
    struct size_syntax_span_map listed = {};
    struct size_size_pair_members_part_list_map hosts = loader_hosts(self);
    EACH (entry, hosts) {
        const struct ast_component *owner =
            &self->units.at[entry->key.first].file.components.at[entry->key.second];
        EACH (part, entry->value) {
            struct syntax_span span = owner->members.lines.at[part->line].span;
            struct slice shown = loader_shown(self, part->unit);
            struct syntax_span *prior = size_syntax_span_map_get(listed, part->unit);
            if (prior) {
                struct syntax_span first = *prior;
                size_syntax_span_map_put(&listed, part->unit, span);
                struct slice message = format("{} is already listed by the `members` line on line {} of {}: "
                                              "a members file belongs to one "
                                              "component, listed once",
                                              shown, first.line, loader_shown(self, first.source_id));
                PUSH(&errors, helpers_name_error(TEXT("contract-members-twice"), message, span));
                continue;
            }
            size_syntax_span_map_put(&listed, part->unit, span);
            struct slice name = owner->name;
            const struct ast_component_option *block = &self->units.at[part->unit].file.members;
            if (!block->some) {
                struct slice message = format(
                    "{} has no `members {}` block: a members file declares the component's members under one",
                    shown, name);
                PUSH(&errors, helpers_name_error(TEXT("contract-members-owner"), message, span));
            } else if (!slice_equal(block->value.name, name)) {
                struct slice message =
                    format("{} holds members of `{}`, but `{}` lists it: its block is `members {}`", shown,
                           block->value.name, name, name);
                PUSH(&errors, helpers_name_error(TEXT("contract-members-owner"), message, block->value.span));
            }
        }
    }
    for (size_t index = 0; index < self->units.count; index++) {
        const struct ast_component_option *block = &self->units.at[index].file.members;
        if (block->some && !size_syntax_span_map_has(listed, index)) {
            struct slice message = format("no `members \"…\"` line in `{}` lists this file, so its members "
                                          "belong to no component: list it "
                                          "in the component's body",
                                          block->value.name);
            PUSH(&errors, helpers_name_error(TEXT("contract-members-unlisted"), message, block->value.span));
        }
    }
    if (errors.count) {
        *error = errors;
        return false;
    }
    struct size_size_pair_members_part_list_map shared = loader_hosts(self);
    EACH (entry, shared) {
        struct compile_error refusal = {};
        if (!loader_share_members(self, entry->key.first, entry->key.second, entry->value, &refusal)) {
            *error = LIST_OF(struct compile_error_list, refusal);
            return false;
        }
    }
    return true;
}

// members.rs:186-254
// Give a component and each of its members blocks the names the others declare, refusing one
// declared in two of its files.
static bool loader_share_members(struct loader *self, size_t host, size_t component,
                                 struct members_part_list parts, struct compile_error *error) {
    // Each file's names: the component's own first, then each block's.
    struct declared_by_file files = {};
    PUSH(&files, members_declared(&self->units.at[host].file.components.at[component]));
    for (uint32_t i = 0; i < parts.count; i++)
        PUSH(&files, members_declared(&self->units.at[parts.at[i].unit].file.members.value));
    struct slice_syntax_span_map first = {};
    EACH (group, files)
        EACH (decl, *group) {
            struct syntax_span *prior = slice_syntax_span_map_get(first, decl->first);
            if (!prior) {
                slice_syntax_span_map_put(&first, decl->first, decl->third);
                continue;
            }
            // One file's two declarations are the type checker's to refuse.
            if (prior->source_id == decl->third.source_id)
                continue;
            struct syntax_span first_span = *prior;
            struct slice message = format("`{}` is declared in {} and in {}: a component's members are one "
                                          "set of names across its files; "
                                          "rename one",
                                          decl->first, loader_shown(self, prior->source_id),
                                          loader_shown(self, decl->third.source_id));
            struct compile_error refusal =
                helpers_name_error(TEXT("contract-members-duplicate"), message, decl->third);
            struct related_location note = {
                first_span, {}, format("`{}` is first declared here", decl->first)};
            refusal.related = LIST_OF(struct related_location_list, note);
            *error = refusal;
            return false;
        }
    // A block's props are its component's; the rest of every other file's names are members it shares.
    struct ast_component *own = &self->units.at[host].file.components.at[component];
    struct slice_list props = {};
    EACH (prop, own->props)
        PUSH(&props, prop->name);
    EACH (inject, own->injects)
        PUSH(&props, inject->name);
    own->members.outer = members_outer(&files, 0, props);
    for (uint32_t i = 0; i < parts.count; i++) {
        struct ast_component *block = &self->units.at[parts.at[i].unit].file.members.value;
        block->members.props = slice_list_clone(props);
        block->members.outer = members_outer(&files, i + 1, props);
    }
    return true;
}

// members.rs:259-267
struct size_option_list loader_listed_by(const struct loader *self) {
    struct size_option_list listed = {};
    for (size_t i = 0; i < self->units.count; i++)
        PUSH(&listed, (struct size_option){});
    for (size_t host = 0; host < self->units.count; host++) {
        EACH (part, self->units.at[host].parts)
            listed.at[part->unit] = (struct size_option){true, host};
    }
    return listed;
}

// members.rs:273-280
struct slice_set_list_slice_set_list_pair loader_bindings_by_file_from(
    const struct loader *self, struct file_ref_summary_list summaries) {
    (void)self;
    struct slice_set_list_slice_set_list_pair out = {};
    EACH (summary, summaries)
        PUSH(&out.first, summary->bound);
    EACH (summary, summaries)
        PUSH(&out.second, summary->members_bound);
    return out;
}

// members.rs:286-338
void loader_splice_members(struct loader *self) {
    struct size_size_pair_members_part_list_map hosts = loader_hosts(self);
    EACH (entry, hosts) {
        struct members_part_list parts = members_part_list_clone(entry->value);
        SORT(&parts, members_part_by_line_descending);
        EACH (part, parts) {
            struct ast_component_option taken = TAKE(&self->units.at[part->unit].file.members);
            struct ast_component block = taken.value;
            struct syntax_span name = name_spans_name(&self->units.at[part->unit].file.names, block.span);
            struct ast_component *c = &self->units.at[entry->key.first].file.components.at[entry->key.second];
            PUSH(&self->sources.member_owners, ((struct syntax_span_slice_pair){name, c->name}));
            struct splice at = c->members.lines.at[part->line].at;
            members_splice(c, at, block);
        }
    }
    // Decide each deferred refusal with the actions from every file of a component: a call in a
    // block, its component's; any other call in a file that lists members files, those of that
    // file's components, each after the splice.
    struct slice_set_list component_of = {};
    for (size_t i = 0; i < self->units.count; i++)
        PUSH(&component_of, (struct slice_set){});
    EACH (entry, hosts)
        EACH (part, entry->value)
            add_action_names(&component_of.at[part->unit],
                             &self->units.at[entry->key.first].file.components.at[entry->key.second]);
    for (size_t index = 0; index < self->units.count; index++) {
        struct deferred_list deferred = TAKE(&self->units.at[index].file.deferred);
        if (!deferred.count)
            continue;
        struct slice_set own = {};
        EACH (c, self->units.at[index].file.components)
            add_action_names(&own, c);
        EACH (d, deferred) {
            struct slice_set component = d->in_block ? component_of.at[index] : (struct slice_set){};
            bool action = slice_set_has(own, d->name) || slice_set_has(component, d->name);
            if (action == d->if_action) {
                struct compile_error error =
                    sources_sources_resolve(&self->sources, compile_error_from_syntax_error(d->error));
                PUSH(&self->refused.errors, error);
            }
        }
    }
}
