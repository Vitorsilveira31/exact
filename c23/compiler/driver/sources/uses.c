// contract/cli/src/sources/uses.rs
#include "../driver.h"

// One name group of a `use` line: the specifier and the names it brings.
struct spec_names {
    struct slice spec;
    struct slice_list names;
};
LIST(spec_names_list, struct spec_names);

static bool size_has(struct size_list list, size_t item) {
    EACH (x, list)
        if (*x == item)
            return true;
    return false;
}

// The first `use` line of a file that names `spec` without a `by platform`.
static const struct use_decl *plain_use(const struct sources_unit *unit, struct slice spec) {
    EACH (u, unit->file.uses)
        if (slice_equal(u->path, spec) && !u->by_platform)
            return u;
    return nullptr;
}

// uses.rs:46-56
bool uses_editable(const struct sources_sources *sources, size_t unit, struct slice root) {
    struct slice path = sources->paths.at[unit];
    struct slice resolved = path;
    struct slice canonical = {};
    struct file_error error = {};
    if (path_canonical(path, &canonical, &error))
        resolved = canonical;
    return sources->origins.at[unit].kind == RESOLVE_ORIGIN_APP && path_starts_with(resolved, root);
}

static bool declares_kind(struct scope_kind_slice_pair_list list, enum scope_kind kind, struct slice name) {
    EACH (pair, list)
        if (pair->first == kind && slice_equal(pair->second, name))
            return true;
    return false;
}

// uses.rs:61-73
const struct module_decl *loader_data_only(const struct loader *self,
                                           struct scope_kind_slice_pair_slice_map_list unique,
                                           struct scope_kind_slice_pair_list found) {
    struct slice *call = nullptr;
    EACH (pair, found)
        if (pair->first == SCOPE_KIND_CALL) {
            call = &pair->second;
            break;
        }
    if (!call)
        return nullptr;
    EACH (unit, self->units) {
        size_t u = unit - self->units.at;
        EACH (m, unit->file.modules) {
            if (!m->data_only)
                continue;
            struct slice *got = scope_kind_slice_pair_slice_map_get(
                unique.at[u], (struct scope_kind_slice_pair){SCOPE_KIND_CALL, m->name});
            if (got && slice_equal(*got, *call))
                return m;
        }
    }
    return nullptr;
}

// uses.rs:251-260
struct slice loader_shown(const struct loader *self, size_t unit) {
    struct slice path = self->sources.paths.at[unit];
    struct slice_option shown = path_strip_prefix(path, self->app_root);
    if (!shown.some) {
        struct slice canonical = {};
        struct file_error error = {};
        if (path_canonical(path, &canonical, &error))
            shown = path_strip_prefix(canonical, self->app_root);
    }
    return shown.some ? shown.value : path;
}

// uses.rs:267-304
static bool clash_brings(const struct loader *self, size_t index, size_t to, enum scope_kind kind,
                         struct slice name) {
    const struct sources_unit *here = &self->units.at[index];
    uint32_t count =
        here->file.uses.count < here->targets.count ? here->file.uses.count : here->targets.count;
    for (uint32_t i = 0; i < count; i++) {
        size_t t = here->targets.at[i];
        if (t == to)
            continue;
        EACH (n, here->file.uses.at[i].names)
            if (slice_equal(use_name_local(n), name) && declares_kind(self->declared.at[t], kind, n->name))
                return true;
    }
    return false;
}

// uses.rs:267-304
struct slice_option loader_clash(const struct loader *self, size_t index, size_t to, struct slice name) {
    EACH (pair, self->declared.at[to]) {
        if (!slice_equal(pair->second, name))
            continue;
        enum scope_kind kind = pair->first;
        if (declares_kind(self->declared.at[index], kind, name))
            return (struct slice_option){true,
                                         format("naming `{}` from `{}` would also bring its {} `{}`, which "
                                                "this file declares: rename one",
                                                name, loader_shown(self, to), scope_kind_what(kind), name)};
        if (clash_brings(self, index, to, kind, name))
            return (struct slice_option){
                true, format("naming `{}` from `{}` would also bring its {} `{}`, which this file already "
                             "names from another file: rename one with `as`",
                             name, loader_shown(self, to), scope_kind_what(kind), name)};
    }
    return (struct slice_option){};
}

// uses.rs:308-327
bool loader_reaches(const struct loader *self, size_t from, size_t to) {
    bool *seen = allocate(self->units.count * sizeof *seen);
    struct size_list stack = {};
    PUSH(&stack, from);
    while (stack.count) {
        size_t u = *POP(&stack);
        if (u == to)
            return true;
        if (!seen[u]) {
            seen[u] = true;
            struct size_list loads = sources_unit_loads(&self->units.at[u]);
            EXTEND(&stack, loads);
            EACH (edge, self->proposed)
                if (edge->first == u)
                    PUSH(&stack, edge->second);
        }
    }
    return false;
}

// uses.rs:332-358
struct slice_option loader_specifier(const struct loader *self, size_t from, size_t to) {
    struct slice_option candidate = loader_candidate_specifier(self, from, to);
    if (!candidate.some)
        return (struct slice_option){};
    struct slice spec = candidate.value;
    struct slice importer = self->sources.paths.at[from];
    struct slice canonical = {};
    struct file_error error = {};
    if (path_canonical(importer, &canonical, &error)) {
        importer = canonical;
    } else {
        struct slice_option missing = cx_missing_file_key(importer);
        if (!missing.some)
            return (struct slice_option){};
        importer = missing.value;
    }
    struct slice_option dir = path_parent(importer);
    if (!dir.some)
        return (struct slice_option){};
    struct active_policy_option policy = self->cx->policy;
    struct resolve_inputs inputs = {
        .policy = policy.some ? &policy.value : nullptr,
        .contract_overlays = {true, self->cx->contract_overlays},
    };
    struct slice_list consulted = {};
    struct unreadable_option unreadable = {};
    struct resolve_resolved resolved = {};
    struct slice_slice_pair resolve_error = {};
    bool bounded = self->declaration_files.boundary.some;
    if (!resolve_reading_in(inputs, spec, dir.value, &self->sources.origins.at[from], self->app_root,
                            &consulted, bounded, &unreadable, &resolved, &resolve_error))
        return (struct slice_option){};
    struct slice target = self->sources.paths.at[to];
    bool same = slice_equal(resolved.key, target);
    if (!same) {
        struct slice target_canonical = {};
        struct file_error target_error = {};
        same = path_canonical(target, &target_canonical, &target_error)
               && slice_equal(target_canonical, resolved.key);
    }
    return same ? (struct slice_option){true, spec} : (struct slice_option){};
}

// uses.rs:77-248
struct use_fix loader_use_fix(const struct loader *self, size_t index,
                              struct scope_missing_elsewhere_pair_list misses) {
    const struct sources_unit *unit = &self->units.at[index];
    struct spec_names_list groups = {};
    struct slice_list unresolved = {};
    struct slice_list seen = {};
    struct size_list brings = {};
    EACH (pair, misses) {
        const struct scope_missing *m = &pair->first;
        const struct elsewhere *e = &pair->second;
        if (slice_list_has(seen, m->name))
            continue;
        PUSH(&seen, m->name);
        struct size_list declaring = {};
        EACH (u, e->declaring)
            if (*u != index)
                PUSH(&declaring, *u);
        if (!slice_equal(e->declared, m->name)) {
            PUSH(&unresolved,
                 format("`{}` is a name the compiler gave `{}` of `{}`: write `{}` and name it in a `use`",
                        m->name, e->declared, e->file, e->declared));
        } else if (declaring.count > 1) {
            struct slice_list files = {};
            EACH (u, declaring)
                PUSH(&files, format("`{}`", loader_shown(self, *u)));
            PUSH(&unresolved, format("`{}` is declared in {}: name it from the one meant", m->name,
                                     slice_join(files, TEXT(" and "))));
        } else {
            struct slice_option clash = loader_clash(self, index, e->unit, m->name);
            if (clash.some) {
                PUSH(&unresolved, clash.value);
            } else if (loader_reaches(self, e->unit, index)) {
                PUSH(&unresolved, format("`{}` is declared in `{}`, which uses this file: naming it here "
                                         "would make a cycle; move it to a file both can use",
                                         m->name, e->file));
            } else {
                struct slice_option spec = loader_specifier(self, index, e->unit);
                if (spec.some) {
                    if (!size_has(brings, e->unit))
                        PUSH(&brings, e->unit);
                    bool found = false;
                    EACH (group, groups)
                        if (slice_equal(group->spec, spec.value)) {
                            PUSH(&group->names, m->name);
                            found = true;
                            break;
                        }
                    if (!found) {
                        struct spec_names group = {spec.value, {}};
                        PUSH(&group.names, m->name);
                        PUSH(&groups, group);
                    }
                } else {
                    PUSH(&unresolved, format("`{}` is declared in `{}`, which no `use` here can reach: name "
                                             "it through a file of this one's root that uses it",
                                             m->name, e->file));
                }
            }
        }
    }
    // A name in a `by platform` line must be in each platform's file, so the fix adds none there.
    struct use_line_list lines = {};
    EACH (group, groups) {
        const struct use_decl *plain = plain_use(unit, group->spec);
        if (plain) {
            struct slice_list all = {};
            EACH (n, plain->names)
                PUSH(&all, n->alias.some ? format("{} as {}", n->name, n->alias.value) : n->name);
            EXTEND(&all, group->names);
            PUSH(&lines, ((struct use_line){.line = {true, plain->span.line},
                                            .text = format("use {} from \"{}\"", slice_join(all, TEXT(", ")),
                                                           group->spec)}));
        } else {
            PUSH(&lines,
                 ((struct use_line){.line = {},
                                    .text = format("use {} from \"{}\"", slice_join(group->names, TEXT(", ")),
                                                   group->spec)}));
        }
    }
    const struct scope_missing_elsewhere_pair *first = &misses.at[0];
    struct builder message = {};
    put_format(&message, "`{}` is a {} declared in `{}`, which this file does not name", first->first.name,
               scope_kind_what(first->first.kind), first->second.file);
    uint32_t others = seen.count - 1;
    if (others > 0)
        put_format(&message, ", and {} more name{} here {} another file's", others, others == 1 ? "" : "s",
                   others == 1 ? "is" : "are");
    struct slice_option file_name = path_file_name(self->sources.paths.at[0]);
    struct slice root_name = file_name.some ? file_name.value : TEXT("app.contract");
    bool offer = uses_editable(&self->sources, index, self->app_root);
    if (lines.count == 1 && unresolved.count == 0) {
        struct use_line *one = &lines.at[0];
        if (one->line.some)
            put_format(&message, ": change line {} to `{}`", one->line.value, one->text);
        else
            put_format(&message, ": add `{}`", one->text);
        if (offer)
            put_format(&message, "; `contract fmt --uses {}` writes it", root_name);
    } else {
        put(&message, TEXT(". This file needs:"));
        EACH (l, lines) {
            if (l->line.some)
                put_format(&message, "\n  line {}: {}", l->line.value, l->text);
            else
                put_format(&message, "\n  a new line: {}", l->text);
        }
        EACH (why, unresolved)
            put_format(&message, "\n  by hand: {}", *why);
        if (offer && lines.count)
            put_format(&message, "\n`contract fmt --uses {}` writes the lines", root_name);
    }
    // The module's operation keeps the built-in `share` from every file of the app.
    for (uint32_t i = 0; i < misses.count; i++) {
        const struct scope_missing_elsewhere_pair *miss = &misses.at[i];
        bool shares = slice_is(miss->first.name, "share");
        if (shares) {
            bool declares_share = false;
            EACH (module, self->units.at[miss->second.unit].file.modules)
                if (slice_is(module->declared, "share"))
                    declares_share = true;
            shares = declares_share;
        }
        if (shares) {
            put_format(&message,
                       ". To send the built-in `share`, rename the operation in `{}`, which takes its place "
                       "in the whole app",
                       miss->second.file);
            break;
        }
    }
    // Each other name where it is first written.
    struct related_location_list related = {};
    struct slice_list noted = {};
    PUSH(&noted, first->first.name);
    EACH (pair, misses) {
        if (slice_list_has(noted, pair->first.name))
            continue;
        PUSH(&noted, pair->first.name);
        PUSH(&related, ((struct related_location){
                           .span = pair->first.span,
                           .note = format("`{}` is a {} declared in `{}`", pair->first.name,
                                          scope_kind_what(pair->first.kind), pair->second.file)}));
    }
    return (struct use_fix){
        .unit = index,
        .path = self->sources.paths.at[index],
        .lines = lines,
        .unresolved = unresolved,
        .brings = brings,
        .error =
            {
                .pass = TEXT("use"),
                .id = TEXT("contract-use-missing"),
                .message = built(&message),
                .span = first->first.span,
                .related = related,
            },
    };
}
