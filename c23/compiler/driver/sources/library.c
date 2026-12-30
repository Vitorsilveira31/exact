// contract/cli/src/sources/library.rs
#include "../driver.h"

static struct ast_file *library_parse_cached(struct slice path, struct slice_ast_file_shared_map *cache);

// The path itself when it cannot be canonicalized, as `unwrap_or_else(|_| p.to_path_buf())`.
static struct slice real_path(struct slice path) {
    struct slice out;
    struct file_error error;
    return path_canonical(path, &out, &error) ? out : path;
}

static int path_order_of(const void *a, const void *b) {
    return path_order(*(const struct slice *)a, *(const struct slice *)b);
}

// library.rs:31-102
struct library_library library_read(const struct sources_sources *sources, struct slice app_root) {
    struct sources_package_list all = packages(nullptr, sources).first;
    struct slice_list roots = {};
    EACH (p, all)
        PUSH(&roots, real_path(p->root));
    struct library_library out = {};
    struct slice_ast_file_shared_map parsed = {};
    EACH (p, all) {
        struct slice text;
        struct file_error io;
        if (!file_read_text(p->manifest, &text, &io))
            continue;
        struct json document = {};
        struct slice parse_error;
        if (!json_parse(text, &document, &parse_error))
            continue;
        struct package_design_option design = resolve_package_design(nullptr, p->root, p->manifest);
        bool ships = design.some && path_is_file(design.value.path);
        bool is_private = false;
        struct json private_member = json_member(&document, TEXT("private"));
        if (!json_is_bool(&private_member, &is_private) || !is_private || !ships)
            continue;
        // By its own name, as identities and designs name it, never the
        // one a `use` reached it by (`books` installed as `@acme/reading`).
        struct slice name = p->name;
        struct json name_member = json_member(&document, TEXT("name"));
        struct slice written_name;
        if (json_is_text(&name_member, &written_name))
            name = written_name;
        PUSH(&out.packages, name);
        struct slice root = real_path(p->root);
        struct slice written = path_join(p->root, resolve_package_entry(&document));
        PUSH(&out.read, written);
        struct slice entry = real_path(written);
        struct resolve_origin origin = {
            .kind = RESOLVE_ORIGIN_PACKAGE,
            .package = {.name = name, .version = p->version, .root = p->root, .manifest = p->manifest},
        };
        struct library_package package = {
            .name = name,
            .root = root,
            .roots = roots,
            .manifest = &document,
        };
        PUSH(&out.read, entry);
        struct ast_file *file = library_parse_cached(entry, &parsed);
        if (!file)
            continue;
        struct slice_slice_pair_list found = {};
        EACH (c, file->components)
            PUSH(&found, ((struct slice_slice_pair){entry, c->name}));
        EACH (u, file->uses) {
            EACH (n, u->names) {
                struct slice_list seen = {};
                PUSH(&seen, entry);
                struct slice_list read = {};
                struct slice_slice_pair_option at =
                    library_package_declared(&package, entry, u->path, n->name, &seen, &read, &parsed);
                if (at.some)
                    PUSH(&found, at.value);
                EXTEND(&out.read, seen);
                EXTEND(&out.read, read);
            }
        }
        // A file with no home is refused as `UNNAMED` where it loads.
        EACH (f, found) {
            struct slice_option home_name = home(f->first, &origin, app_root);
            if (home_name.some)
                PUSH(&out.components, format("{}#{}", home_name.value, f->second));
        }
    }
    SORT(&out.components, slice_order);
    DEDUP(&out.components, slice_order);
    SORT(&out.read, path_order_of);
    DEDUP(&out.read, path_order_of);
    return out;
}

// library.rs:104-117
static struct ast_file *library_parse_cached(struct slice path, struct slice_ast_file_shared_map *cache) {
    struct ast_file **cached = slice_ast_file_shared_map_get(*cache, path);
    if (cached)
        return *cached;
    struct ast_file *parsed = nullptr;
    struct slice text;
    struct file_error io;
    if (file_read_text(path, &text, &io)) {
        struct ast_file *file = NEW(struct ast_file);
        struct syntax_error syntax = {};
        if (parser_parse(text, file, &syntax))
            parsed = file;
    }
    slice_ast_file_shared_map_put(cache, path, parsed);
    return parsed;
}

// library.rs:133-146
struct slice_slice_pair_option library_package_target(const struct library_package *self, struct slice from,
                                                      struct slice used) {
    struct slice base;
    struct slice sub;
    if (slice_strip_prefix(used, format("{}/", self->name), &sub)) {
        struct slice_option mapped = resolve_package_subpath(self->manifest, sub);
        if (mapped.some) {
            struct slice rest = mapped.value;
            slice_strip_prefix(mapped.value, TEXT("./"), &rest);
            base = path_join(self->root, rest);
        } else {
            base = path_join(self->root, sub);
        }
    } else if (slice_starts(used, TEXT("."))) {
        struct slice_option parent = path_parent(from);
        if (!parent.some)
            return (struct slice_slice_pair_option){};
        base = path_join(parent.value, used);
    } else {
        return (struct slice_slice_pair_option){};
    }
    struct slice with = format("{}.contract", base);
    struct slice written;
    if (path_is_file(base))
        written = base;
    else if (path_is_file(with))
        written = with;
    else
        return (struct slice_slice_pair_option){};
    struct slice real;
    struct file_error io;
    if (!path_canonical(written, &real, &io))
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {written, real}};
}

// A path list's `contains`, by path equality.
static bool path_list_has(struct slice_list list, struct slice path) {
    EACH (item, list)
        if (path_same(*item, path))
            return true;
    return false;
}

// library.rs:153-184
struct slice_slice_pair_option library_package_declared(const struct library_package *self, struct slice from,
                                                        struct slice used, struct slice name,
                                                        struct slice_list *seen, struct slice_list *read,
                                                        struct slice_ast_file_shared_map *cache) {
    struct slice_slice_pair_option found = library_package_target(self, from, used);
    if (!found.some)
        return (struct slice_slice_pair_option){};
    struct slice written = found.value.first;
    struct slice target = found.value.second;
    // Both: a link retargeted is a changed input.
    PUSH(read, written);
    // The last root that holds the target, as `max_by_key` takes the last of equal keys.
    bool has_owner = false;
    struct slice owner = {};
    EACH (r, self->roots) {
        if (path_starts_with(target, *r) && (!has_owner || r->length >= owner.length)) {
            owner = *r;
            has_owner = true;
        }
    }
    if (!has_owner || path_order(owner, self->root) != 0 || path_list_has(*seen, target))
        return (struct slice_slice_pair_option){};
    PUSH(seen, target);
    struct ast_file *file = library_parse_cached(target, cache);
    if (!file)
        return (struct slice_slice_pair_option){};
    EACH (c, file->components) {
        if (slice_equal(c->name, name))
            return (struct slice_slice_pair_option){true, {target, name}};
    }
    EACH (u, file->uses) {
        EACH (n, u->names) {
            if (!slice_equal(n->alias.some ? n->alias.value : n->name, name))
                continue;
            struct slice_slice_pair_option at =
                library_package_declared(self, target, u->path, n->name, seen, read, cache);
            if (at.some)
                return at;
            break;
        }
    }
    return (struct slice_slice_pair_option){};
}
