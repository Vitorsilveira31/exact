// contract/cli/src/sources/uses.rs
#include "../driver.h"

static struct loader uses_root_loader(struct compile_cx *cx, struct slice app_root, struct slice root,
                                      struct slice root_key, struct slice src);
static bool loader_check_collection_ports(const struct loader *self, struct sources_unit_ref_list units,
                                          struct compile_error_list *error);
static struct slice_size_range_pair_list loader_load_beside(struct loader *self, struct slice root_key,
                                                            struct slice_set left_out);
static struct size_set loader_reached_with_fixes(const struct loader *self, size_t reached);

// The first `use` of `unit` that names `to`; with `plain`, the first whose path does not start with a dot.
static const struct use_decl *uses_named(const struct sources_unit *unit, size_t to, bool plain) {
    for (uint32_t i = 0; i < unit->file.uses.count && i < unit->targets.count; i++) {
        const struct use_decl *u = &unit->file.uses.at[i];
        if (unit->targets.at[i] == to && (!plain || !slice_starts(u->path, TEXT("."))))
            return u;
    }
    return nullptr;
}

// The path of `path` made canonical, or joined to the app's root when it cannot be read.
static struct slice uses_canonical(const struct loader *self, struct slice path) {
    struct slice out = {};
    if (path_canonical(path, &out, nullptr))
        return out;
    return path_join(self->app_root, path);
}

// The names of the normal components of a path, as `Component::Normal` gives them.
static struct slice_list uses_normal_names(struct slice path) {
    struct slice_list names = {};
    struct path_component_list parts = path_components(path);
    EACH (part, parts)
        if (part->kind == PATH_NORMAL)
            PUSH(&names, part->text);
    return names;
}

// The index after the last `use` line; else the first line that is not a comment; else the end.
static uint32_t uses_insert_at(struct slice_list lines) {
    for (uint32_t i = lines.count; i-- > 0;)
        if (slice_starts(slice_trim_start(lines.at[i]), TEXT("use ")))
            return i + 1;
    for (uint32_t i = 0; i < lines.count; i++)
        if (!slice_starts(slice_trim_start(lines.at[i]), TEXT("//")))
            return i;
    return lines.count;
}

static uint32_t uses_truncated(uint32_t count, uint32_t to) {
    return count > to ? to : count;
}

// The units that `reach` names, or all of them when `reach` is null, as references.
static struct sources_unit_ref_list uses_unit_refs(const struct loader *self, const struct size_set *reach) {
    struct sources_unit_ref_list refs = {};
    for (uint32_t i = 0; i < self->units.count; i++)
        if (!reach || size_set_has(*reach, i))
            PUSH(&refs, &self->units.at[i]);
    return refs;
}

// The errors resolved against `sources`, each with its file.
static struct compile_error_list uses_resolve_all(const struct sources_sources *sources,
                                                  struct compile_error_list all) {
    EACH (error, all)
        *error = sources_sources_resolve(sources, *error);
    return all;
}

static bool uses_is_cached(void *context, struct slice key) {
    return slice_size_map_has(((const struct loader *)context)->cache, key);
}

// Adds `item` to `seen` and queues it for the walk when it is new.
static void uses_reach(struct size_set *seen, struct size_list *todo, size_t item) {
    if (size_set_add(seen, item))
        PUSH(todo, item);
}

static int uses_path_order(const void *a, const void *b) {
    return path_order(*(const struct slice *)a, *(const struct slice *)b);
}

// uses.rs:360-392
struct slice_option loader_candidate_specifier(const struct loader *self, size_t from, size_t to) {
    const struct use_decl *own = uses_named(&self->units.at[from], to, false);
    if (own)
        return (struct slice_option){true, own->path};
    // A package's or a built-in's name reads the same from any file.
    for (uint32_t unit = 0; unit < self->units.count; unit++) {
        const struct use_decl *u = uses_named(&self->units.at[unit], to, true);
        if (u)
            return (struct slice_option){true, u->path};
    }
    // A relative path stays inside one root (D9).
    const struct resolve_origin *origins = self->sources.origins.at;
    struct slice_option root_from = resolve_origin_root(&origins[from], self->app_root);
    if (!root_from.some)
        return (struct slice_option){};
    struct slice_option root_to = resolve_origin_root(&origins[to], self->app_root);
    if (!root_to.some || !path_same(root_from.value, root_to.value))
        return (struct slice_option){};
    struct slice_option from_dir = path_parent(uses_canonical(self, self->sources.paths.at[from]));
    if (!from_dir.some)
        return (struct slice_option){};
    return uses_relative(from_dir.value, uses_canonical(self, self->sources.paths.at[to]));
}

// uses.rs:397-416
struct slice_option uses_relative(struct slice dir, struct slice to) {
    struct slice_list dirs = uses_normal_names(dir);
    struct slice_list targets = uses_normal_names(to);
    uint32_t common = 0;
    while (common < dirs.count && common < targets.count && slice_equal(dirs.at[common], targets.at[common]))
        common++;
    struct slice rest = slice_join(SUBLIST(targets, common, targets.count), TEXT("/"));
    if (!rest.length)
        return (struct slice_option){};
    if (common == dirs.count)
        return (struct slice_option){true, format("./{}", rest)};
    return (struct slice_option){true, format("{}{}", slice_repeat(TEXT("../"), dirs.count - common), rest)};
}

// uses.rs:422-465
struct slice uses_apply(struct slice src, struct use_line_list lines) {
    struct slice bom = TEXT("");
    struct slice without_bom = {};
    if (slice_strip_prefix(src, TEXT("\xEF\xBB\xBF"), &without_bom)) {
        bom = TEXT("\xEF\xBB\xBF");
        src = without_bom;
    }
    struct slice_list out = slice_lines(src);
    EACH (l, lines) {
        if (!l->line.some || l->line.value < 1 || l->line.value > out.count)
            continue;
        struct slice *at = &out.at[l->line.value - 1];
        // What follows the path's closing quote: `from "` opens it.
        struct slice tail = {};
        uint32_t from = slice_find(*at, TEXT("from \""), 0);
        if (from != NONE) {
            uint32_t quote = slice_find(*at, TEXT("\""), from + 6);
            if (quote != NONE)
                tail = slice_from(*at, quote + 1);
        }
        struct slice indent = slice_to(*at, at->length - slice_trim_start(*at).length);
        *at = format("{}{}{}", indent, l->text, tail);
    }
    struct slice_list added = {};
    EACH (l, lines)
        if (!l->line.some)
            PUSH(&added, l->text);
    if (added.count) {
        uint32_t at = uses_insert_at(out);
        for (uint32_t k = 0; k < added.count; k++)
            INSERT(&out, at + k, added.at[k]);
    }
    struct builder b = {};
    put(&b, bom);
    put(&b, slice_join(out, TEXT("\n")));
    if (slice_ends(src, TEXT("\n")))
        put(&b, TEXT("\n"));
    return built(&b);
}

// uses.rs:468-476
// A loader holding the root at `root_key` alone, `src` its text.
static struct loader uses_root_loader(struct compile_cx *cx, struct slice app_root, struct slice root,
                                      struct slice root_key, struct slice src) {
    return loader_new(cx, app_root, root, root_key, src, root_key);
}

// uses.rs:487-554
bool uses_use_fixes(struct compile_cx *cx, struct slice path, struct slice src, struct slice app_root,
                    struct use_fix_list *out, struct compile_error_list *error) {
    struct slice root_key = {};
    if (!path_canonical(path, &root_key, nullptr))
        root_key = path;
    struct slice_set left_out = {};
    struct slice_option design = {};
    struct slice_option design_path = sources_design_path_in(cx, path);
    if (design_path.some) {
        struct slice text = {};
        if (sources_read_design(cx, design_path.value, &text, nullptr))
            design = (struct slice_option){true, text};
    }
    bool dial = dials_runtime(design);
    for (;;) {
        struct loader loader = uses_root_loader(cx, app_root, path, root_key, src);
        struct compile_error_list load_errors = {};
        bool loaded = loader_load_source(&loader, root_key, src, 0, &load_errors);
        if (loader.refused.errors.count) {
            *error = TAKE(&loader.refused.errors);
            return false;
        }
        if (!loaded) {
            *error = uses_resolve_all(&loader.sources, load_errors);
            return false;
        }
        TRY(loader_check_collection_ports(&loader, uses_unit_refs(&loader, nullptr), error));
        size_t reached = loader.units.count;
        struct slice_size_range_pair_list beside = loader_load_beside(&loader, root_key, left_out);
        struct ast_file_syntax_scope_scope_list_pair scoped = {};
        struct compile_error_list scope_errors = {};
        if (loader_scope(&loader, dial, &scoped, &scope_errors)) {
            *out = (struct use_fix_list){};
            return true;
        }
        // A refusal in what only a neighbour brought: leave it out.
        struct size_list culprits = {};
        EACH (e, scope_errors) {
            for (uint32_t i = 0; i < beside.count; i++) {
                const struct size_range *ids = &beside.at[i].second;
                if (e->span.source_id >= ids->start && e->span.source_id < ids->end) {
                    PUSH(&culprits, i);
                    break;
                }
            }
        }
        if (loader.fixes.count == 0 && culprits.count) {
            EACH (culprit, culprits)
                slice_set_add(&left_out, beside.at[*culprit].first);
            continue;
        }
        if (loader.fixes.count == 0) {
            *error = uses_resolve_all(&loader.sources, scope_errors);
            return false;
        }
        struct size_set reach = loader_reached_with_fixes(&loader, reached);
        TRY(loader_check_collection_ports(&loader, uses_unit_refs(&loader, &reach), error));
        struct use_fix_list fixes = TAKE(&loader.fixes);
        *out = (struct use_fix_list){};
        EACH (fix, fixes) {
            if (!size_set_has(reach, fix->unit))
                continue;
            // Only the app's own files are written: a package's, or one a link leads outside the app to, is said.
            if (!uses_editable(&loader.sources, fix->unit, app_root))
                fix->lines.count = 0;
            fix->error = sources_sources_resolve(&loader.sources, fix->error);
            PUSH(out, *fix);
        }
        return true;
    }
}

// uses.rs:557-567
static bool loader_check_collection_ports(const struct loader *self, struct sources_unit_ref_list units,
                                          struct compile_error_list *error) {
    TRY(loader_check_collection_count(self, units, error));
    EACH (unit, units) {
        struct lower_error refusal = {};
        if (!collection_check_collection_port(&(*unit)->file, &refusal)) {
            struct compile_error resolved =
                sources_sources_resolve(&self->sources, compile_error_from_lower_error(refusal));
            *error = (struct compile_error_list){};
            PUSH(error, resolved);
            return false;
        }
    }
    return true;
}

// uses.rs:572-617
// Load each neighbour of the root that nothing reached and `left_out` does not name, as a unit no
// `use` names; for each, the source ids its load added. One that does not load is put back as it
// was.
static struct slice_size_range_pair_list loader_load_beside(struct loader *self, struct slice root_key,
                                                            struct slice_set left_out) {
    struct slice_size_range_pair_list beside = {};
    struct slice_option policy_root = compile_cx_policy_root(self->cx);
    struct slice_list keys = uses_unreached(root_key, policy_root, uses_is_cached, self);
    EACH (key, keys) {
        struct slice_option text = workspace_policy_read_for_diagnostics(
            self->cx->policy.some ? &self->cx->policy.value : nullptr, *key);
        if (!text.some)
            continue;
        if (slice_set_has(left_out, *key) || slice_size_map_has(self->cache, *key))
            continue;
        uint32_t units = self->units.count;
        struct slice_size_map cache = slice_size_map_clone(self->cache);
        uint32_t refused = self->refused.errors.count;
        uint32_t hidden = self->refused.hidden.count;
        PUSH(&self->sources.paths, *key);
        PUSH(&self->sources.origins, (struct resolve_origin){.kind = RESOLVE_ORIGIN_APP});
        PUSH(&self->sources.digests, load_digest(text.value));
        PUSH(&self->sources.texts, text.value);
        PUSH(&self->active, *key);
        struct compile_error_list load_errors = {};
        bool loaded = loader_load_source(self, *key, text.value, units, &load_errors);
        (void)POP(&self->active);
        if (!loaded || self->refused.errors.count > refused || self->refused.whole) {
            self->units.count = uses_truncated(self->units.count, units);
            self->refused.errors.count = refused;
            self->refused.hidden.count = hidden;
            self->refused.whole = false;
            self->cache = cache;
            struct sources_sources *sources = &self->sources;
            sources->paths.count = uses_truncated(sources->paths.count, units);
            sources->origins.count = uses_truncated(sources->origins.count, units);
            sources->digests.count = uses_truncated(sources->digests.count, units);
            sources->homes.count = uses_truncated(sources->homes.count, units);
            sources->texts.count = uses_truncated(sources->texts.count, units);
        } else {
            slice_size_map_put(&self->cache, *key, units);
            PUSH(&beside, ((struct slice_size_range_pair){*key, {units, self->units.count}}));
        }
    }
    return beside;
}

// uses.rs:622-641
// The units the root reaches through the `use` and `members` lines written and the ones the fixes
// write (`brings`, never an edge a fix refused, such as a cycle's); the first `reached` units are
// the root's own program.
static struct size_set loader_reached_with_fixes(const struct loader *self, size_t reached) {
    struct size_set seen = {};
    struct size_list todo = {};
    for (size_t i = 0; i < reached; i++)
        uses_reach(&seen, &todo, i);
    while (todo.count) {
        size_t at = *POP(&todo);
        EACH (next, sources_unit_loads(&self->units.at[at]))
            uses_reach(&seen, &todo, *next);
        EACH (fix, self->fixes) {
            if (fix->unit != at || !fix->lines.count
                || self->sources.origins.at[at].kind != RESOLVE_ORIGIN_APP
                || !path_starts_with(fix->path, self->app_root))
                continue;
            EACH (next, fix->brings)
                uses_reach(&seen, &todo, *next);
        }
    }
    return seen;
}

// uses.rs:647-666
struct slice_list uses_unreached(struct slice root, struct slice_option policy_root,
                                 bool (*reached)(void *context, struct slice), void *context) {
    struct slice_option parent = path_parent(root);
    struct slice dir = parent.some ? parent.value : TEXT(".");
    struct directory_entry_list entries = {};
    if (!directory_entries(dir, &entries, nullptr))
        return (struct slice_list){};
    struct slice_list out = {};
    EACH (entry, entries) {
        struct slice canonical = {};
        if (!path_canonical(entry->path, &canonical, nullptr))
            continue;
        if (!path_starts_with(canonical, dir)
            || (policy_root.some && !path_starts_with(canonical, policy_root.value))
            || !path_is_file(canonical))
            continue;
        struct slice_option extension = path_extension(canonical);
        if (!extension.some || !slice_equal(extension.value, TEXT("contract")))
            continue;
        if (slice_ends(canonical, TEXT(".test.contract")))
            continue;
        if (path_same(canonical, root) || reached(context, canonical))
            continue;
        PUSH(&out, canonical);
    }
    SORT(&out, uses_path_order);
    return out;
}

// uses.rs:671-683
// The program-unique names of the components that take `style: sizing?`.
struct slice_set uses_sized_components(struct sources_unit_list units,
                                       struct scope_kind_slice_pair_slice_map_list unique) {
    struct slice_set sized = {};
    for (uint32_t i = 0; i < units.count && i < unique.count; i++) {
        EACH (component, sizing_sized_components(&units.at[i].file)) {
            struct scope_kind_slice_pair key = {.first = SCOPE_KIND_COMPONENT, .second = (*component)->name};
            struct slice *name = scope_kind_slice_pair_slice_map_get(unique.at[i], key);
            if (name)
                slice_set_add(&sized, *name);
        }
    }
    return sized;
}
