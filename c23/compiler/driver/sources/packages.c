// contract/cli/src/sources/packages.rs
#include "../driver.h"

static bool packages_listed(struct slice_list paths, struct slice path) {
    EACH (p, paths)
        if (path_same(*p, path))
            return true;
    return false;
}

static bool packages_root_listed(struct sources_package_list packages, struct slice root) {
    EACH (p, packages)
        if (path_same(p->root, root))
            return true;
    return false;
}

// packages.rs:16-65
struct sources_package_list_slice_list_pair packages(struct active_policy *policy,
                                                     const struct sources_sources *sources) {
    struct sources_package_list all = sources_package_list_clone(sources->packages);
    struct slice_list read = {};
    for (uint32_t i = 0; i < sources->paths.count && i < sources->origins.count; i++) {
        const struct resolve_origin *origin = &sources->origins.at[i];
        if (origin->kind != RESOLVE_ORIGIN_PACKAGE)
            continue;
        struct slice package_root = origin->package.root;
        struct slice_option parent = path_parent(sources->paths.at[i]);
        if (!parent.some)
            continue;
        EACH (ancestor, path_ancestors(parent.value)) {
            if (!path_starts_with(*ancestor, package_root) || path_same(*ancestor, package_root))
                break;
            struct slice manifest = path_join(*ancestor, TEXT("package.json"));
            if (path_is_file(manifest) && !packages_listed(read, manifest))
                PUSH(&read, manifest);
            struct slice_option text = workspace_policy_read_for_diagnostics(policy, manifest);
            struct json json = {};
            struct slice parse_error = {};
            if (!text.some || !json_parse(text.value, &json, &parse_error))
                continue;
            struct json name_json = json_member(&json, TEXT("name"));
            struct slice name = {};
            if (!json_is_text(&name_json, &name))
                continue;
            struct json version_json = json_member(&json, TEXT("version"));
            struct slice version = {};
            json_is_text(&version_json, &version);
            struct slice root = *ancestor;
            struct slice canonical = {};
            struct file_error canonical_error = {};
            if (path_canonical(*ancestor, &canonical, &canonical_error))
                root = canonical;
            if (!packages_root_listed(all, root)) {
                struct sources_package found = {name, version, root, path_join(root, TEXT("package.json"))};
                PUSH(&all, found);
            }
            break;
        }
    }
    // One directory installed under two names is one package here.
    struct sources_package_list kept = {};
    struct slice_list seen = {};
    EACH (p, all) {
        bool first = !packages_listed(seen, p->root);
        PUSH(&seen, p->root);
        if (first)
            PUSH(&kept, *p);
    }
    return (struct sources_package_list_slice_list_pair){kept, read};
}

// packages.rs:98-107
struct compile_error packages_refusal(struct slice id, struct slice path, struct slice message) {
    return (struct compile_error){
        .pass = TEXT("use"),
        .id = id,
        .message = message,
        .file = {true, path},
    };
}

struct packages_designs_probe {
    struct slice_set *absent;
    struct slice_list *observed;
};

static void packages_designs_probe_path(void *context, struct slice path, bool optional_absent) {
    struct packages_designs_probe *probe = context;
    if (optional_absent)
        slice_set_add(probe->absent, path);
    if (probe->observed)
        PUSH(probe->observed, path);
}

// Sets the home of the last of `count` sources, the others having none.
static void packages_set_home(struct slice_option_list *homes, uint32_t count, struct slice home) {
    while (homes->count < count)
        PUSH(homes, {});
    homes->count = count;
    homes->at[count - 1] = (struct slice_option){true, home};
}

// packages.rs:116-157
bool packages_designs(struct active_policy *policy, struct sources_sources *sources, bool bindable,
                      struct slice_list *observed, struct design_source_list *out,
                      struct compile_error *error) {
    // A vendored package's `package.json` is an input as a `use`d one's is.
    struct slice_list manifests = packages(policy, sources).second;
    EACH (m, manifests)
        if (!packages_listed(sources->consulted, *m))
            PUSH(&sources->consulted, *m);
    struct slice_set absent = {};
    struct packages_designs_probe probe_state = {&absent, observed};
    struct design_source_sources_package_pair_list read = {};
    if (!packages_read(policy, sources, bindable, packages_designs_probe_path, &probe_state, &read, error))
        return false;
    sources->absent_package_designs = absent;
    struct design_source_list designs = {};
    EACH (pair, read) {
        struct design_source design = pair->first;
        struct sources_package package = pair->second;
        PUSH(&sources->paths, design.path);
        struct resolve_origin origin = {
            .kind = RESOLVE_ORIGIN_PACKAGE,
            .package = {package.name, package.version, package.root, package.manifest},
        };
        PUSH(&sources->origins, origin);
        PUSH(&sources->digests, load_digest(design.text));
        PUSH(&sources->texts, design.text);
        packages_set_home(&sources->homes, sources->paths.count, design.home);
        design.source_id = sources->paths.count - 1;
        PUSH(&designs, design);
    }
    *out = designs;
    return true;
}

// packages.rs:161-235
bool packages_read(struct active_policy *policy, const struct sources_sources *sources, bool bindable,
                   void (*probe)(void *context, struct slice, bool), void *context,
                   struct design_source_sources_package_pair_list *out, struct compile_error *error) {
    struct design_source_sources_package_pair_list found = {};
    struct sources_package_list all = packages(policy, sources).first;
    EACH (package, all) {
        struct package_design_option option =
            resolve_package_design(policy, package->root, package->manifest);
        if (!option.some)
            continue;
        struct package_design design = option.value;
        struct slice path = design.path;
        bool optional_absent = !design.named && !path_is_file(path);
        probe(context, path, optional_absent);
        if (optional_absent)
            continue;
        struct slice real = {};
        struct file_error canonical_error = {};
        bool inside =
            path_starts_with(path, package->root)
            && (!path_exists(path)
                || (path_canonical(path, &real, &canonical_error) && path_starts_with(real, package->root)));
        if (!inside) {
            *error = packages_refusal(
                TEXT("forma-unreadable"), path,
                format("the package `{}`'s design `{}` is outside the package", design.name, path));
            return false;
        }
        struct slice text = {};
        struct file_error read_error = {};
        if (!file_read_text(path, &text, &read_error)) {
            *error = packages_refusal(
                TEXT("forma-unreadable"), path,
                format("the package `{}`'s design `{}`: {}", design.name, path, read_error.text));
            return false;
        }
        struct slice ns = resolve_namespace(design.name);
        EACH (other, found) {
            if (other->first.package.some && slice_equal(resolve_namespace(other->first.package.value), ns)) {
                *error =
                    packages_refusal(TEXT("forma-package-name"), path,
                                     format("the packages `{}` and `{}` both ship a design under `{}.`: a "
                                            "package's tokens are named by the "
                                            "last part of its name, and no app line can tell these apart",
                                            other->first.package.value, design.name, ns));
                return false;
            }
        }
        struct slice_option stripped = path_strip_prefix(path, package->root);
        struct slice rest = stripped.some ? slice_replace(stripped.value, TEXT("\\"), TEXT("/")) : path;
        struct design_source source = {
            .path = path,
            .home = format("{}/{}", design.name, rest),
            .text = text,
            .bindable = bindable,
            .package = {true, design.name},
            .root = {true, package->root},
        };
        PUSH(&found, {source, *package});
    }
    *out = found;
    return true;
}
