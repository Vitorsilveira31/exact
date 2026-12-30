// contract/cli/src/resolve.rs
#include "driver.h"

static struct slice_option resolve_workspace_root(struct active_policy *policy, struct slice app);

// The refusal of a resolution: its id and its message.
static bool resolve_refuse(struct slice_slice_pair *error, struct slice id, struct slice message) {
    *error = (struct slice_slice_pair){id, message};
    return false;
}

// The contract overlays a relative use can hold: a missing `.contract` file of the app that an
// overlay names is resolved to its key.
struct resolve_held_inputs {
    const struct resolve_origin *from;
    struct active_policy *policy;
    struct slice_slice_map_option overlays;
};

static struct slice_option resolve_held_path(void *context, struct slice path) {
    const struct resolve_held_inputs *held = context;
    if (held->from->kind != RESOLVE_ORIGIN_APP)
        return (struct slice_option){};
    struct slice_option extension = path_extension(path);
    if (!extension.some || !slice_is(extension.value, "contract"))
        return (struct slice_option){};
    if (!held->overlays.some || !held->overlays.value.count)
        return (struct slice_option){};
    struct slice_option key = cx_missing_file_key(path);
    if (!key.some)
        return (struct slice_option){};
    bool inside = !held->policy || path_starts_with(key.value, held->policy->root);
    if (!inside || !slice_slice_map_has(held->overlays.value, key.value))
        return (struct slice_option){};
    return key;
}

// resolve.rs:13-16
static const uint8_t MOTION_BYTES[] = {
#embed "../../../contract/lib/motion.contract"
};
static const uint8_t CONTENT_BYTES[] = {
#embed "../../../contract/lib/content.contract"
};
static struct slice_slice_pair BUILTIN_PAIRS[] = {
    {TEXT("exact:motion"), {(const char *)MOTION_BYTES, sizeof MOTION_BYTES}},
    {TEXT("exact:content"), {(const char *)CONTENT_BYTES, sizeof CONTENT_BYTES}},
};
static const struct slice_slice_pair_list BUILTINS = {BUILTIN_PAIRS, 2, 0};

// resolve.rs:43-49
struct slice_option resolve_origin_root(const struct resolve_origin *self, struct slice app_root) {
    switch (self->kind) {
    case RESOLVE_ORIGIN_APP:
        return (struct slice_option){true, app_root};
    case RESOLVE_ORIGIN_PACKAGE:
        return (struct slice_option){true, self->package.root};
    case RESOLVE_ORIGIN_BUILTIN:
    case RESOLVE_ORIGIN_PINNED:
        return (struct slice_option){};
    }
    UNREACHABLE("unknown origin");
}

// resolve.rs:61-63
bool resolve_resolved_read(const struct resolve_resolved *self, struct slice app, struct slice *out,
                           struct file_error *error) {
    return resolve_resolved_read_in(self, nullptr, app, out, error);
}

// resolve.rs:65-87
bool resolve_resolved_read_in(const struct resolve_resolved *self, struct active_policy *policy,
                              struct slice app, struct slice *out, struct file_error *error) {
    if (self->origin.kind == RESOLVE_ORIGIN_PINNED) {
        struct slice id = self->origin.pinned;
        if (slice_starts(id, TEXT("local/"))) {
            struct slice why = {};
            if (local_declaration(app, id, out, &why))
                return true;
            *error = file_error_of(FILE_INVALID_DATA, why);
            return false;
        }
        return workspace_policy_read_bounded_under(policy, resolve_pinned_declarations(), self->key, true,
                                                   out, error);
    }
    struct slice_option root = resolve_origin_root(&self->origin, app);
    if (!root.some) {
        *error = file_error_other(TEXT("built-ins have no source file"));
        return false;
    }
    return resolve_read_under_in(policy, root.value, self->key, out, error);
}

// resolve.rs:92-94
bool resolve_read_under(struct slice root, struct slice key, struct slice *out, struct file_error *error) {
    return resolve_read_under_in(nullptr, root, key, out, error);
}

// resolve.rs:96-102
bool resolve_read_under_in(struct active_policy *policy, struct slice root, struct slice key,
                           struct slice *out, struct file_error *error) {
    return workspace_policy_read_bounded_under(policy, root, key, false, out, error);
}

// resolve.rs:131-140
bool resolve_within(struct slice spec, struct slice dir, const struct resolve_origin *from,
                    struct slice app_root, struct slice_list *consulted, bool bounded,
                    struct resolve_resolved *out, struct slice_slice_pair *error) {
    return resolve_within_in(nullptr, spec, dir, from, app_root, consulted, bounded, out, error);
}

// resolve.rs:142-164
bool resolve_within_in(struct active_policy *policy, struct slice spec, struct slice dir,
                       const struct resolve_origin *from, struct slice app_root, struct slice_list *consulted,
                       bool bounded, struct resolve_resolved *out, struct slice_slice_pair *error) {
    struct resolve_inputs inputs = {policy, {}};
    struct unreadable_option unreadable = {};
    return resolve_reading_in(inputs, spec, dir, from, app_root, consulted, bounded, &unreadable, out, error);
}

// resolve.rs:181-298
bool resolve_reading_in(struct resolve_inputs inputs, struct slice spec, struct slice dir,
                        const struct resolve_origin *from, struct slice app_root,
                        struct slice_list *consulted, bool bounded, struct unreadable_option *unreadable,
                        struct resolve_resolved *out, struct slice_slice_pair *error) {
    if (slice_starts(spec, TEXT("exact:"))) {
        EACH (builtin, BUILTINS) {
            if (!slice_equal(builtin->first, spec))
                continue;
            out->key = builtin->first;
            out->builtin = (struct slice_option){true, builtin->second};
            out->origin = (struct resolve_origin){RESOLVE_ORIGIN_BUILTIN};
            return true;
        }
        struct slice_list known = {};
        EACH (builtin, BUILTINS)
            PUSH(&known, format("`{}`", builtin->first));
        return resolve_refuse(
            error, TEXT("contract-use-builtin"),
            format("no built-in module `{}`; the built-ins are {}", spec, slice_join(known, TEXT(", "))));
    }
    struct active_policy *policy = inputs.policy;
    if (slice_starts(spec, TEXT("./")) || slice_starts(spec, TEXT("../"))) {
        struct resolve_held_inputs held = {from, policy, inputs.contract_overlays};
        return resolve_relative(spec, dir, from, app_root, consulted, unreadable, resolve_held_path, &held,
                                out, error);
    }
    if (slice_starts(spec, TEXT("/")) || slice_find(spec, TEXT("\\"), 0) != NONE || !spec.length)
        return resolve_refuse(
            error, TEXT("contract-use-path"),
            format("`{}` is not a portable specifier: write `./file.contract`, `exact:name`, or a "
                   "package name",
                   spec));
    uint32_t slash = slice_find(spec, TEXT("/"), 0);
    struct slice first = slash == NONE ? spec : slice_to(spec, slash);
    if (slice_ends(first, TEXT(".contract")))
        return resolve_refuse(error, TEXT("contract-use-path"),
                              format("`{}` is a file, not a package: write `./{}`", spec, spec));
    if (from->kind == RESOLVE_ORIGIN_BUILTIN)
        return resolve_refuse(error, TEXT("contract-use-path"),
                              format("a built-in module uses only built-ins, not `{}`", spec));
    struct slice slug = {};
    if (slice_strip_prefix(spec, TEXT("local/"), &slug)) {
        if (from->kind != RESOLVE_ORIGIN_APP && from->kind != RESOLVE_ORIGIN_PACKAGE)
            return resolve_refuse(error, TEXT("contract-use-local"),
                                  format("Import `{}` from an app or package source.", spec));
        // Resolve the reserved namespace before package lookup, even on a
        // refusal. The schema reader validates the specifier and the roster.
        PUSH(consulted, path_join(app_root, TEXT("app.json")));
        struct slice_option bound = {};
        if (policy)
            bound = (struct slice_option){true, policy->root};
        struct slice_list paths = {};
        struct slice why = {};
        bool readable = local_inputs_within(app_root, spec, bound, &paths, &why);
        // The repair of a refused link can be in any of these.
        if (!readable && path_is_link(path_join(path_join(app_root, TEXT("modules")), slug))) {
            for (struct slice_option folder = path_parent(app_root); folder.some;
                 folder = path_parent(folder.value))
                PUSH(consulted, path_join(folder.value, TEXT("package.json")));
        }
        if (!readable)
            return resolve_refuse(error, TEXT("contract-use-local"), why);
        EXTEND(consulted, paths);
        out->key = path_join(path_join(path_join(app_root, TEXT("modules")), slug), TEXT("module.contract"));
        out->builtin = (struct slice_option){};
        out->origin = (struct resolve_origin){RESOLVE_ORIGIN_PINNED, .pinned = spec};
        return true;
    }
    struct slice_option importer_root = resolve_origin_root(from, app_root);
    struct slice importer = importer_root.some ? importer_root.value : app_root;
    struct slice bound_root = path_starts_with(importer, app_root) ? app_root : importer;
    struct slice_option policy_root = {};
    if (policy)
        policy_root = (struct slice_option){true, policy->root};
    bool effective_bounded = bounded || policy_root.some;
    struct slice_option ws = {};
    if (effective_bounded)
        ws = resolve_workspace_root(policy, app_root);
    struct slice_option boundary = {};
    if (effective_bounded) {
        struct slice bound = resolve_package_boundary(policy, spec, dir, bound_root, importer, ws);
        if (policy_root.some && !path_starts_with(bound, policy_root.value))
            bound = policy_root.value;
        boundary = (struct slice_option){true, bound};
    }
    return resolve_package(policy, spec, dir, consulted, boundary, true, unreadable, out, error);
}

// resolve.rs:301-308
bool resolve_view(struct slice spec, struct slice app, struct slice_list *consulted, bool bounded,
                  struct resolve_resolved *out, struct slice_slice_pair *error) {
    return resolve_view_in(nullptr, spec, app, consulted, bounded, out, error);
}

// resolve.rs:310-332
bool resolve_view_in(struct active_policy *policy, struct slice spec, struct slice app,
                     struct slice_list *consulted, bool bounded, struct resolve_resolved *out,
                     struct slice_slice_pair *error) {
    struct slice_option policy_root = {};
    if (policy)
        policy_root = (struct slice_option){true, policy->root};
    bool effective_bounded = bounded || policy_root.some;
    struct slice_option ws = {};
    if (effective_bounded)
        ws = resolve_workspace_root(policy, app);
    struct slice_option boundary = {};
    if (effective_bounded) {
        struct slice bound = resolve_package_boundary(policy, spec, app, app, app, ws);
        if (policy_root.some && !path_starts_with(bound, policy_root.value))
            bound = policy_root.value;
        boundary = (struct slice_option){true, bound};
    }
    struct unreadable_option unreadable = {};
    return resolve_package(policy, spec, app, consulted, boundary, false, &unreadable, out, error);
}

// resolve.rs:334-402
bool resolve_relative(struct slice spec, struct slice dir, const struct resolve_origin *from,
                      struct slice app_root, struct slice_list *consulted,
                      struct unreadable_option *unreadable,
                      struct slice_option (*held)(void *context, struct slice), void *context,
                      struct resolve_resolved *out, struct slice_slice_pair *error) {
    struct slice_option root_option = resolve_origin_root(from, app_root);
    if (!root_option.some)
        return resolve_refuse(error, TEXT("contract-use-path"),
                              format("a built-in module uses only built-ins, not `{}`", spec));
    struct slice root = root_option.value;
    struct slice_list parts = slice_split(spec, TEXT("/"));
    for (uint32_t i = 0; i < parts.count; i++)
        if (!parts.at[i].length || (slice_equal(parts.at[i], TEXT(".")) && i > 0))
            return resolve_refuse(error, TEXT("contract-use-path"),
                                  format("`{}` has an empty or `.` segment", spec));
    struct slice target = path_join(dir, spec);
    // Watched by the path written (without its `.` segments, as watchers
    // name it): creating it, or retargeting a link there, builds again.
    // Both ways a watcher may name it: folded, as Node's `resolve` folds
    // `..`, and as written, through any link before the `..`. A folded path
    // that leaves the root names no file of this program (a link before the
    // `..` led back inside), so it is not recorded.
    struct slice folded = resolve_lexical(target);
    if (path_starts_with(folded, root))
        PUSH(consulted, folded);
    struct path_component_list components = path_components(target);
    struct path_component_list kept = {};
    EACH (component, components)
        if (component->kind != PATH_CURRENT)
            PUSH(&kept, *component);
    PUSH(consulted, path_of(kept));
    struct slice canonical = {};
    struct file_error failure = {};
    bool found = path_canonical(target, &canonical, &failure);
    if (!found && failure.kind == FILE_NOT_FOUND) {
        struct slice_option link = held(context, target);
        if (link.some) {
            canonical = link.value;
            found = true;
        }
    }
    if (!found) {
        unreadable->some = true;
        unreadable->value.kind = UNREADABLE_PATH;
        unreadable->value.path = folded;
        return resolve_refuse(error, TEXT("contract-use-unreadable"), format("`{}`: {}", spec, failure.text));
    }
    if (!path_starts_with(canonical, root)) {
        struct slice what = from->kind == RESOLVE_ORIGIN_PACKAGE
                                ? format("the package `{}`", from->package.name)
                                : TEXT("the app directory");
        return resolve_refuse(error, TEXT("contract-use-path"), format("`{}` leaves {}", spec, what));
    }
    if (!resolve_contract_file(spec, canonical, from->kind == RESOLVE_ORIGIN_PACKAGE, error))
        return false;
    out->key = canonical;
    out->builtin = (struct slice_option){};
    out->origin = *from;
    return true;
}

// resolve.rs:407-421
struct slice resolve_lexical(struct slice path) {
    struct path_component_list out = {};
    struct path_component_list parts = path_components(path);
    EACH (component, parts) {
        if (component->kind == PATH_CURRENT)
            continue;
        if (component->kind == PATH_PARENT) {
            struct path_component *last = LAST(out);
            if (last && last->kind != PATH_ROOT && last->kind != PATH_PREFIX) {
                (void)POP(&out);
                continue;
            }
            PUSH(&out, ((struct path_component){PATH_PARENT, TEXT("..")}));
            continue;
        }
        PUSH(&out, *component);
    }
    return path_of(out);
}

// resolve.rs:425-435
bool resolve_contract_file(struct slice spec, struct slice key, bool in_package,
                           struct slice_slice_pair *error) {
    struct slice_option file_name = path_file_name(key);
    bool declaration = in_package && file_name.some && slice_is(file_name.value, "exact.json");
    struct slice_option extension = path_extension(key);
    if (declaration || (extension.some && slice_is(extension.value, "contract")))
        return true;
    return resolve_refuse(error, TEXT("contract-use-path"),
                          format("`{}` resolves to a file that is not `.contract`", spec));
}

// Whether the package.json under `root` names `app`, a folder below it, in its workspaces.
static bool resolve_workspace_includes(struct active_policy *policy, struct slice root, struct slice app) {
    struct slice text = {};
    struct file_error failure = {};
    if (!resolve_read_under_in(policy, root, path_join(root, TEXT("package.json")), &text, &failure))
        return false;
    struct json manifest = {};
    struct slice why = {};
    if (!json_parse(text, &manifest, &why))
        return false;
    struct slice_option member = path_strip_prefix(app, root);
    return member.some && linked_includes(&manifest, member.value);
}

// resolve.rs:437-455
static struct slice_option resolve_workspace_root(struct active_policy *policy, struct slice app) {
    struct slice_option policy_root = {};
    if (policy)
        policy_root = (struct slice_option){true, policy->root};
    for (struct slice_option root = path_parent(app); root.some; root = path_parent(root.value)) {
        if (policy_root.some && !path_starts_with(root.value, policy_root.value))
            break;
        if (resolve_workspace_includes(policy, root.value, app))
            return root;
    }
    return (struct slice_option){};
}
